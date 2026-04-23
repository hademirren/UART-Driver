#include "uart.h"
#include "mini_printf.h"

/*
 * LOOPBACK STRESS TEST
 *
 * Wire PA9 (TX) directly to PA10 (RX) with a jumper wire.
 * Blasts bytes out and checks they come back identical.
 *
 * This is how we caught the ring buffer race condition. At 115200
 * baud the TX interrupt fires fast enough to corrupt the buffer
 * if you dont protect it with a critical section. At 9600 it never
 * showed up because the ISR timing was too relaxed. Took like two
 * hours of staring at hex dumps to figure that out.
 */

#define TEST_SIZE      4096    // total bytes to send
#define CHUNK_SIZE     64      // send in bursts to stress the buffer
#define TIMEOUT_LOOPS  500000  // busy wait ceiling before we give up

// ghetto delay (no systick set up)
static void spin_delay(volatile uint32_t count) {
    while (count--) {
        __asm volatile ("NOP");
    }
}

void run_loopback_test(void) {
    uart_printf("\r\n");
    uart_printf("=== UART LOOPBACK STRESS TEST ===\r\n");
    uart_printf("baud: 115200 | payload: %u bytes\r\n", TEST_SIZE);
    uart_printf("make sure TX to RX jumper is connected\r\n\r\n");

    // small delay so the banner actually gets out the wire
    spin_delay(200000);

    uint32_t errors = 0;
    uint32_t bytes_verified = 0;
    uint32_t timeouts = 0;

    // send a known pattern and verify what loops back
    for (uint32_t offset = 0; offset < TEST_SIZE; offset += CHUNK_SIZE) {
        uint8_t tx_buf[CHUNK_SIZE];
        uint8_t rx_buf[CHUNK_SIZE];

        uint32_t this_chunk = CHUNK_SIZE;
        if (offset + this_chunk > TEST_SIZE) {
            this_chunk = TEST_SIZE - offset;
        }

        // fill with a rotating pattern so every byte is unique ish
        for (uint32_t i = 0; i < this_chunk; i++) {
            tx_buf[i] = (uint8_t)((offset + i) & 0xFF);
        }

        // blast it out
        int sent = uart_send(tx_buf, this_chunk);
        if ((uint32_t)sent != this_chunk) {
            uart_printf("WARN: only queued %d of %u\r\n", sent, this_chunk);
        }

        // wait for loopback. bytes go out TX, through the jumper, back in RX
        uint32_t received = 0;
        uint32_t wait_count = 0;

        while (received < this_chunk) {
            int got = uart_read(&rx_buf[received], this_chunk - received);
            if (got > 0) {
                received += (uint32_t)got;
                wait_count = 0;  // reset timeout
            } else {
                wait_count++;
                if (wait_count > TIMEOUT_LOOPS) {
                    uart_printf("TIMEOUT at offset %u (got %u of %u)\r\n",
                                offset, received, this_chunk);
                    timeouts++;
                    break;
                }
            }
        }

        // compare byte by byte
        for (uint32_t i = 0; i < received; i++) {
            if (rx_buf[i] != tx_buf[i]) {
                if (errors < 10) {
                    // only print first few so we dont flood the terminal
                    uart_printf("MISMATCH byte %u: sent 0x%X got 0x%X\r\n",
                                offset + i, tx_buf[i], rx_buf[i]);
                }
                errors++;
            }
            bytes_verified++;
        }
    }

    // let any remaining TX bytes drain out
    while (uart_tx_busy()) {
        spin_delay(100);
    }
    spin_delay(100000);

    // print the results
    uart_printf("\r\n=== RESULTS ===\r\n");
    uart_printf("bytes sent:     %u\r\n", uart_get_tx_count());
    uart_printf("bytes received: %u\r\n", uart_get_rx_count());
    uart_printf("bytes verified: %u\r\n", bytes_verified);
    uart_printf("mismatches:     %u\r\n", errors);
    uart_printf("timeouts:       %u\r\n", timeouts);
    uart_printf("RX overruns:    %u\r\n", uart_get_overrun_count());

    if (errors == 0 && timeouts == 0) {
        uart_printf("\r\nPASS: %u bytes clean at 115200 baud\r\n", bytes_verified);
    } else {
        uart_printf("\r\nFAIL: check wiring and buffer logic\r\n");
    }
}
