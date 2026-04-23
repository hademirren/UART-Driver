/*
 * STM32F103C8T6 (the Blue Pill board)
 * 64K flash starting at 0x08000000
 * 20K SRAM starting at 0x20000000
 */

MEMORY {
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 64K
    SRAM  (rwx) : ORIGIN = 0x20000000, LENGTH = 20K
}

/* stack starts at the very top of RAM */
_estack = ORIGIN(SRAM) + LENGTH(SRAM);

SECTIONS {
    /* vector table and code go in flash */
    .text : {
        . = ALIGN(4);
        KEEP(*(.isr_vector))   /* vector table has to be first, hardware looks here */
        *(.text)
        *(.text*)
        *(.rodata)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    /* this tells us where initialized data lives in flash before we copy it */
    _sidata = LOADADDR(.data);

    /* initialized globals get copied from flash to RAM by our startup code */
    .data : {
        . = ALIGN(4);
        _sdata = .;
        *(.data)
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > SRAM AT > FLASH

    /* zero initialized globals */
    .bss : {
        . = ALIGN(4);
        _sbss = .;
        *(.bss)
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > SRAM
}
