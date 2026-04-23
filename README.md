# Bare Metal UART Driver for ARM Cortex M3

Interrupt driven UART driver written from scratch in C for the STM32F103 (Blue Pill board). Talks directly to memory mapped peripheral registers. No HAL, no RTOS, no standard library. Just registers and vibes.

## Whats in here

```
uart.h           register definitions and the driver API
uart.c           the actual driver: ring buffers, ISR, state machines
mini_printf.h/c  lightweight printf over serial (%d %u %x %s %c)
loopback_test.c  stress test that sends 4096 bytes at 115200 baud
startup.c        vector table, .data/.bss init, reset handler
main.c           entry point: init, demo output, run the test
linker.ld        memory layout for STM32F103C8 (64K flash, 20K RAM)
Makefile         cross compile and flash targets
```

## Hardware you need

**Board:** STM32F103C8T6 "Blue Pill" (any Cortex M3 will work with minor register tweaks)

**Programmer:** ST Link V2 (the cheap clones off amazon work perfectly fine)

**Serial:** USB to UART adapter hooked up to PA9 (TX) and PA10 (RX)

### Loopback test wiring

For the stress test just connect PA9 directly to PA10 with a jumper wire. Thats literally it. TX feeds straight back into RX.

## How to build

```bash
# install the toolchain (ubuntu/debian)
sudo apt install gcc-arm-none-eabi

# build everything
make

# flash it onto the board via ST Link
make flash
```

## About the race condition

This is the interesting part. The original `uart_send()` didnt wrap the ring buffer access in a critical section. At 9600 baud this was totally fine because the ISR and the main code never stepped on each other. But at 115200 baud the TXE interrupt fires fast enough that the ISR can pull a byte from the ring buffer right in between our `ring_free()` check and `ring_put()` call inside `uart_send()`, which corrupts the head/tail pointers.

Showed up as garbled bytes in the loopback test. Only at full throughput, never at slow speeds. Took a while to figure out because the bug literally disappears if you slow down the baud rate.

The fix is simple: save PRIMASK, disable interrupts, do the buffer operation, restore PRIMASK. Its maybe 10 CPU cycles of added latency. See the big comment block in `uart.c` inside `uart_send()`.

## What you should see on serial

Connect at 115200 8N1 and you get this:

```
=== BARE METAL UART DRIVER ===
target: STM32F103 (Cortex M3)
baud:   115200
config: 8N1, interrupt driven
buffer: 256 bytes TX + 256 bytes RX

printf demo:
signed:   -42
unsigned: 3000000
hex:      0xDEADBEEF
string:   hello from bare metal
char:     !
percent:  100%

=== UART LOOPBACK STRESS TEST ===
baud: 115200 | payload: 4096 bytes
make sure TX to RX jumper is connected

=== RESULTS ===
bytes sent:     4096
bytes received: 4096
bytes verified: 4096
mismatches:     0
timeouts:       0
RX overruns:    0

PASS: 4096 bytes clean at 115200 baud
```

## How it actually works (quick overview)

**Initialization:** Turn on the peripheral clocks, configure PA9 as alt function push pull and PA10 as floating input, calculate the BRR divider from the 72MHz APB2 clock, enable the USART with TX/RX on and the RX interrupt armed. TX interrupt stays off until we have data to send.

**Sending:** `uart_send()` copies bytes into a 256 byte ring buffer (inside a critical section to avoid the race condition described above), flips the TX state machine to ACTIVE, and enables the TXE interrupt. From there the ISR takes over and feeds bytes to the hardware one at a time until the buffer is empty, then it shuts off the TXE interrupt and goes back to IDLE.

**Receiving:** The RXNE interrupt fires every time a byte arrives. The ISR stuffs it into the RX ring buffer. If the buffer is full it transitions to the OVERRUN state and increments a counter so you know you lost data. Calling `uart_read()` pulls bytes out.

**Printf:** Built on top of `uart_send()`. Parses the format string character by character, handles each specifier with simple integer to string conversion. No heap allocation, no floating point, nothing fancy. Just enough to print debug telemetry over serial.
