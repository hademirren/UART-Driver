#ifndef MINI_PRINTF_H
#define MINI_PRINTF_H

/*
 * tiny printf that writes directly over UART
 * supports: %d, %u, %x, %X, %c, %s, %%
 * no floats, no width/padding, keeps the binary small
 */

void uart_printf(const char *fmt, ...);

// if you just want a raw string with no formatting overhead
void uart_puts(const char *str);

#endif // MINI_PRINTF_H
