# bare metal UART driver build
# needs arm-none-eabi-gcc (install via apt or the ARM website)

TARGET = uart_driver
BUILD  = build

# toolchain
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size

# source files
SRCS = startup.c uart.c mini_printf.c loopback_test.c main.c

# compiler flags
CFLAGS  = -mcpu=cortex-m3 -mthumb
CFLAGS += -std=c99 -Wall -Wextra -Werror
CFLAGS += -Os                      # optimize for size, its embedded
CFLAGS += -ffunction-sections -fdata-sections  # let linker strip dead code
CFLAGS += -ffreestanding -nostdlib  # no libc, no crt0

# linker flags
LDFLAGS  = -T linker.ld
LDFLAGS += -Wl,--gc-sections       # garbage collect unused sections
LDFLAGS += -Wl,-Map=$(BUILD)/$(TARGET).map
LDFLAGS += --specs=nosys.specs      # stubs for syscalls we never call
LDFLAGS += -lgcc                    # need this for integer division helpers

# object files
OBJS = $(addprefix $(BUILD)/, $(SRCS:.c=.o))

# targets

all: $(BUILD)/$(TARGET).bin $(BUILD)/$(TARGET).hex
	@$(SIZE) $(BUILD)/$(TARGET).elf

# link everything together
$(BUILD)/$(TARGET).elf: $(OBJS) linker.ld
	$(CC) $(CFLAGS) $(OBJS) -o $@ $(LDFLAGS)

# raw binary for flashing
$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

# intel hex format (some flasher tools want this instead)
$(BUILD)/$(TARGET).hex: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O ihex $< $@

# compile individual source files
$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $(BUILD)

clean:
	rm -rf $(BUILD)

# flash with st link
flash: $(BUILD)/$(TARGET).bin
	st-flash write $< 0x08000000

# flash with openocd if you prefer that
flash-openocd: $(BUILD)/$(TARGET).elf
	openocd -f interface/stlink.cfg -f target/stm32f1x.cfg \
		-c "program $< verify reset exit"

.PHONY: all clean flash flash-openocd
