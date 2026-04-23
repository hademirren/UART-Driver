#include "mini_printf.h"
#include "uart.h"
#include <stdarg.h>

/* internal helpers */

// send one char over UART
static void put_char(char c) {
    uint8_t byte = (uint8_t)c;
    uart_send(&byte, 1);
}

// send a null terminated string
static void put_string(const char *s) {
    if (s == NULL) {
        put_string("(null)");
        return;
    }
    while (*s) {
        put_char(*s++);
    }
}

// unsigned int to string in whatever base you want
// buf needs 12 chars max (32 bit = 10 digits + sign + null)
static void put_unsigned(uint32_t val, int base, int uppercase) {
    char buf[12];
    int i = 0;

    const char *digits = uppercase
        ? "0123456789ABCDEF"
        : "0123456789abcdef";

    if (val == 0) {
        put_char('0');
        return;
    }

    // build the string backwards
    while (val > 0) {
        buf[i++] = digits[val % base];
        val /= base;
    }

    // now spit it out in the right order
    while (i > 0) {
        put_char(buf[--i]);
    }
}

// signed version, careful with INT32_MIN
static void put_signed(int32_t val) {
    if (val < 0) {
        put_char('-');
        put_unsigned((uint32_t)(-(val + 1)) + 1, 10, 0);
    } else {
        put_unsigned((uint32_t)val, 10, 0);
    }
}

/* public stuff */

void uart_puts(const char *str) {
    put_string(str);
    put_char('\r');
    put_char('\n');
}

void uart_printf(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);

    while (*fmt) {
        if (*fmt != '%') {
            put_char(*fmt++);
            continue;
        }

        fmt++;  // skip the %

        switch (*fmt) {
            case 'd':
            case 'i':
                put_signed(va_arg(args, int32_t));
                break;

            case 'u':
                put_unsigned(va_arg(args, uint32_t), 10, 0);
                break;

            case 'x':
                put_unsigned(va_arg(args, uint32_t), 16, 0);
                break;

            case 'X':
                put_unsigned(va_arg(args, uint32_t), 16, 1);
                break;

            case 'c':
                // char gets promoted to int in varargs, thats just how C works
                put_char((char)va_arg(args, int));
                break;

            case 's':
                put_string(va_arg(args, const char *));
                break;

            case '%':
                put_char('%');
                break;

            case '\0':
                // someone put a % at the very end of their format string
                goto done;

            default:
                // unknown specifier, just print it literally
                put_char('%');
                put_char(*fmt);
                break;
        }

        fmt++;
    }

done:
    va_end(args);
}
