#include "uart.h"

/* single global driver instance (no malloc on bare metal) */

static uart_driver_t drv;

/* quick critical sections so the ISR doesnt mess with our buffers */

// save interrupt state and kill interrupts
static inline uint32_t critical_enter(void) {
    uint32_t primask;
    __asm volatile ("MRS %0, PRIMASK" : "=r" (primask));
    __asm volatile ("CPSID I" ::: "memory");
    return primask;
}

// put interrupts back how they were
static inline void critical_exit(uint32_t primask) {
    __asm volatile ("MSR PRIMASK, %0" :: "r" (primask) : "memory");
}

/* ring buffer helpers */

// how many bytes sitting in the buffer right now
static inline uint32_t ring_count(const ring_buf_t *rb) {
    return (rb->head - rb->tail) & (UART_BUF_SIZE - 1);
}

// room left before we wrap around
static inline uint32_t ring_free(const ring_buf_t *rb) {
    return (UART_BUF_SIZE - 1) - ring_count(rb);
}

static inline int ring_empty(const ring_buf_t *rb) {
    return rb->head == rb->tail;
}

// shove a byte in
static inline int ring_put(ring_buf_t *rb, uint8_t byte) {
    if (ring_free(rb) == 0) return -1;  // full
    rb->buf[rb->head & (UART_BUF_SIZE - 1)] = byte;
    rb->head++;
    return 0;
}

// pull a byte out
static inline int ring_get(ring_buf_t *rb, uint8_t *byte) {
    if (ring_empty(rb)) return -1;  // nothing there
    *byte = rb->buf[rb->tail & (UART_BUF_SIZE - 1)];
    rb->tail++;
    return 0;
}

/* clock and GPIO setup */

static void uart_clock_init(void) {
    // turn on GPIOA and USART1 peripheral clocks
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_USART1EN;
}

static void uart_gpio_init(void) {
    // PA9  = USART1_TX, needs to be alt function push pull at 50MHz
    // PA10 = USART1_RX, needs to be floating input
    //
    // CRH handles pins 8 thru 15, each pin gets 4 config bits
    // PA9 lives at bits [7:4], PA10 lives at bits [11:8]

    uint32_t crh = GPIOA->CRH;

    // wipe PA9 and PA10 config
    crh &= ~(0xFU << 4);   // PA9
    crh &= ~(0xFU << 8);   // PA10

    // PA9: CNF=10 (alt push pull), MODE=11 (50MHz output)
    crh |= (0xBU << 4);

    // PA10: CNF=01 (floating input), MODE=00 (input mode)
    crh |= (0x4U << 8);

    GPIOA->CRH = crh;
}

/* baud rate calculation */

// assuming 72MHz APB2 clock which is the standard STM32F103 config
#define APB2_CLOCK_HZ  72000000U

static void uart_set_baud(uint32_t baud) {
    // BRR register is fixed point: [15:4] mantissa, [3:0] fraction
    // dividing the clock by baud gives us the right value directly
    uint32_t div = APB2_CLOCK_HZ / baud;
    USART1->BRR = div;
}

/* enable the USART1 interrupt in NVIC */

static void uart_nvic_enable(void) {
    // IRQ 37 lives in ISER1 (handles IRQs 32 thru 63)
    // bit position is 37 minus 32 which is 5
    NVIC_ISER1 |= (1U << (USART1_IRQn - 32));
}

/* public: set everything up */

void uart_init(uint32_t baud) {
    // zero out all driver state
    drv.tx_ring.head = 0;
    drv.tx_ring.tail = 0;
    drv.rx_ring.head = 0;
    drv.rx_ring.tail = 0;
    drv.tx_state = TX_IDLE;
    drv.rx_state = RX_IDLE;
    drv.rx_overrun_count = 0;
    drv.tx_bytes_sent = 0;
    drv.rx_bytes_received = 0;

    uart_clock_init();
    uart_gpio_init();

    // kill USART while we configure it
    USART1->CR1 &= ~USART_CR1_UE;

    uart_set_baud(baud);

    // 8N1 is the reset default so nothing to set here
    USART1->CR2 = 0;   // 1 stop bit
    USART1->CR3 = 0;   // no flow control

    // turn on RX interrupt now, TX interrupt stays off til we actually have data
    USART1->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE | USART_CR1_UE;

    uart_nvic_enable();
}

/* public: queue bytes to go out over TX */

int uart_send(const uint8_t *data, size_t len) {
    if (data == NULL || len == 0) return 0;

    int queued = 0;

    // THIS is where the race condition was hiding.
    //
    // the original version of this function didnt have the critical
    // section below. at 9600 baud nobody ever noticed because the
    // ISR timing was too relaxed and things never collided. but at
    // 115200 the TXE interrupt fires fast enough that the ISR can
    // yank a byte out of the ring buffer right in between our
    // ring_free() check and ring_put() call, which corrupts the
    // head/tail pointers. showed up as garbled bytes in the loopback
    // test, only at full throughput, never at slow speeds. classic.
    //
    // fix: disable interrupts while we touch the buffer. its blunt
    // but the critical section is maybe 10 cycles so the latency
    // hit is basically nothing.

    uint32_t state = critical_enter();

    for (size_t i = 0; i < len; i++) {
        if (ring_put(&drv.tx_ring, data[i]) != 0) {
            break;  // buffer full, stop here
        }
        queued++;
    }

    // kick the TX state machine awake if it was sleeping
    if (queued > 0 && drv.tx_state == TX_IDLE) {
        drv.tx_state = TX_ACTIVE;
        // flip on the TXE interrupt and let the ISR take over
        USART1->CR1 |= USART_CR1_TXEIE;
    }

    critical_exit(state);

    return queued;
}

/* public: grab whatever bytes have come in on RX */

int uart_read(uint8_t *data, size_t max_len) {
    if (data == NULL || max_len == 0) return 0;

    int count = 0;

    uint32_t state = critical_enter();

    for (size_t i = 0; i < max_len; i++) {
        uint8_t byte;
        if (ring_get(&drv.rx_ring, &byte) != 0) {
            break;  // nothing left
        }
        data[i] = byte;
        count++;
    }

    // if we were stuck in overrun, reading frees up space so go back to normal
    if (count > 0 && drv.rx_state == RX_OVERRUN) {
        drv.rx_state = RX_RECEIVING;
    }

    critical_exit(state);

    return count;
}

/* public: check if TX is still working through the buffer */

int uart_tx_busy(void) {
    return drv.tx_state == TX_ACTIVE;
}

uint32_t uart_get_overrun_count(void) {
    return drv.rx_overrun_count;
}

uint32_t uart_get_tx_count(void) {
    return drv.tx_bytes_sent;
}

uint32_t uart_get_rx_count(void) {
    return drv.rx_bytes_received;
}

/* ISR: this is where the actual byte shuffling happens */

void USART1_IRQHandler(void) {
    uint32_t sr = USART1->SR;

    /* RX side: a byte came in */
    if (sr & USART_SR_RXNE) {
        uint8_t byte = (uint8_t)(USART1->DR & 0xFF);

        // first byte wakes us up from idle
        if (drv.rx_state == RX_IDLE) {
            drv.rx_state = RX_RECEIVING;
        }

        if (ring_put(&drv.rx_ring, byte) != 0) {
            // nowhere to put it, byte is lost
            drv.rx_state = RX_OVERRUN;
            drv.rx_overrun_count++;
            // still had to read DR to clear the flag though
        } else {
            drv.rx_bytes_received++;
        }
    }

    // hardware overrun flag (must read SR then DR to clear it)
    if (sr & USART_SR_ORE) {
        (void)USART1->DR;  // dummy read to clear
        drv.rx_overrun_count++;
    }

    /* TX side: hardware wants the next byte */
    if ((sr & USART_SR_TXE) && (USART1->CR1 & USART_CR1_TXEIE)) {
        uint8_t byte;
        if (ring_get(&drv.tx_ring, &byte) == 0) {
            // feed it
            USART1->DR = byte;
            drv.tx_bytes_sent++;
        } else {
            // buffer is empty, we're done for now
            USART1->CR1 &= ~USART_CR1_TXEIE;  // shut off TX interrupt
            drv.tx_state = TX_IDLE;
        }
    }
}
