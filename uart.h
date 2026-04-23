#ifndef UART_H
#define UART_H

#include <stdint.h>
#include <stddef.h>

/* STM32F103 memory map (from RM0008 reference manual) */

// base addresses pulled straight from the datasheet
#define PERIPH_BASE       0x40000000U
#define APB2_BASE         (PERIPH_BASE + 0x10000U)
#define AHB_BASE          (PERIPH_BASE + 0x20000U)

#define RCC_BASE          (AHB_BASE + 0x1000U)
#define GPIOA_BASE        (APB2_BASE + 0x0800U)
#define USART1_BASE       (APB2_BASE + 0x3800U)

/* RCC (clock control) */

typedef struct {
    volatile uint32_t CR;
    volatile uint32_t CFGR;
    volatile uint32_t CIR;
    volatile uint32_t APB2RSTR;
    volatile uint32_t APB1RSTR;
    volatile uint32_t AHBENR;
    volatile uint32_t APB2ENR;     // this is the one we care about
    volatile uint32_t APB1ENR;
    volatile uint32_t BDCR;
    volatile uint32_t CSR;
} RCC_TypeDef;

#define RCC  ((RCC_TypeDef *)RCC_BASE)

// APB2ENR bit positions
#define RCC_APB2ENR_USART1EN  (1U << 14)
#define RCC_APB2ENR_IOPAEN    (1U << 2)

/* GPIO */

typedef struct {
    volatile uint32_t CRL;     // pins 0 thru 7
    volatile uint32_t CRH;     // pins 8 thru 15
    volatile uint32_t IDR;
    volatile uint32_t ODR;
    volatile uint32_t BSRR;
    volatile uint32_t BRR;
    volatile uint32_t LCKR;
} GPIO_TypeDef;

#define GPIOA  ((GPIO_TypeDef *)GPIOA_BASE)

/* USART registers */

typedef struct {
    volatile uint32_t SR;      // status
    volatile uint32_t DR;      // data (read for RX, write for TX)
    volatile uint32_t BRR;     // baud rate
    volatile uint32_t CR1;     // control 1
    volatile uint32_t CR2;     // control 2
    volatile uint32_t CR3;     // control 3
    volatile uint32_t GTPR;    // guard time and prescaler
} USART_TypeDef;

#define USART1  ((USART_TypeDef *)USART1_BASE)

// SR flags
#define USART_SR_TXE    (1U << 7)   // tx register empty
#define USART_SR_TC     (1U << 6)   // transmission complete
#define USART_SR_RXNE   (1U << 5)   // rx register not empty
#define USART_SR_ORE    (1U << 3)   // overrun
#define USART_SR_FE     (1U << 1)   // framing error

// CR1 flags
#define USART_CR1_UE    (1U << 13)  // usart enable
#define USART_CR1_TXEIE (1U << 7)   // tx empty interrupt
#define USART_CR1_RXNEIE (1U << 5)  // rx not empty interrupt
#define USART_CR1_TE    (1U << 3)   // transmitter enable
#define USART_CR1_RE    (1U << 2)   // receiver enable

/* NVIC (nested vector interrupt controller) */

// USART1 sits at IRQ 37 on the STM32F103
#define USART1_IRQn  37

#define NVIC_ISER_BASE  0xE000E100U
#define NVIC_ISER1  (*(volatile uint32_t *)(NVIC_ISER_BASE + 0x04U))

/* ring buffer config */

// 256 keeps the mask trick simple (power of 2)
#define UART_BUF_SIZE  256

/* TX state machine */

typedef enum {
    TX_IDLE,       // nothing to send
    TX_ACTIVE,     // ISR is draining the buffer
} uart_tx_state_t;

/* RX state machine */

typedef enum {
    RX_IDLE,       // waiting for first byte
    RX_RECEIVING,  // actively getting data
    RX_OVERRUN,    // buffer full, dropping bytes
} uart_rx_state_t;

/* ring buffer */

typedef struct {
    volatile uint8_t buf[UART_BUF_SIZE];
    volatile uint32_t head;   // write position
    volatile uint32_t tail;   // read position
} ring_buf_t;

/* driver state (single instance, no dynamic alloc on bare metal) */

typedef struct {
    ring_buf_t tx_ring;
    ring_buf_t rx_ring;
    uart_tx_state_t tx_state;
    uart_rx_state_t rx_state;
    uint32_t rx_overrun_count;   // debug counter
    uint32_t tx_bytes_sent;
    uint32_t rx_bytes_received;
} uart_driver_t;

/* public API */

void     uart_init(uint32_t baud);
int      uart_send(const uint8_t *data, size_t len);
int      uart_read(uint8_t *data, size_t max_len);
int      uart_tx_busy(void);
uint32_t uart_get_overrun_count(void);
uint32_t uart_get_tx_count(void);
uint32_t uart_get_rx_count(void);

// exposed so the vector table can find it
void     USART1_IRQHandler(void);

#endif // UART_H
