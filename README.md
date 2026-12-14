# Bare Metal UART Driver for ARM Cortex M3

just registers and vibes :)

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

For the stress test just connect PA9 directly to PA10 with a jumper wire. TX feeds straight back into RX.

## How to build

```bash
# install the toolchain (ubuntu/debian)
sudo apt install gcc-arm-none-eabi

# build everything
make

# flash it onto the board via ST Link
make flash
```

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
**Printf:** Built on top of `uart_send()`. Parses the format string character by character, handles each specifier with simple integer to string conversion. No heap allocation, no floating point, nothing fancy. Just enough to print debug telemetry over serial.
