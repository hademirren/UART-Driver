#include "uart.h"
#include "mini_printf.h"

// lives in loopback_test.c
extern void run_loopback_test(void);

// busy delay (no OS, no systick, just vibes)
static void delay(volatile uint32_t count) {
    while (count--) {
        __asm volatile ("NOP");
    }
}

int main(void) {
    // fire up UART at 115200 8N1
    uart_init(115200);

    // prove the printf works, this is our debug telemetry channel
    uart_printf("=== BARE METAL UART DRIVER ===\r\n");
    uart_printf("target: STM32F103 (Cortex M3)\r\n");
    uart_printf("baud:   115200\r\n");
    uart_printf("config: 8N1, interrupt driven\r\n");
    uart_printf("buffer: %d bytes TX + %d bytes RX\r\n",
                UART_BUF_SIZE, UART_BUF_SIZE);

    // show off all the format specifiers
    uart_printf("\r\nprintf demo:\r\n");
    uart_printf("signed:   %d\r\n", -42);
    uart_printf("unsigned: %u\r\n", 3000000);
    uart_printf("hex:      0x%X\r\n", 0xDEADBEEF);
    uart_printf("string:   %s\r\n", "hello from bare metal");
    uart_printf("char:     %c\r\n", '!');
    uart_printf("percent:  100%%\r\n");

    delay(500000);  // let that flush out

    // run the loopback test (needs a TX to RX jumper wire)
    run_loopback_test();

    // done, park here forever
    uart_printf("\r\ndone. halting.\r\n");
    while (1) {
        __asm volatile ("WFI");  // sleep til next interrupt
    }

    return 0;  // never gets here
}
