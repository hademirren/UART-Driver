#include <stdint.h>

/* symbols the linker script gives us */

extern uint32_t _estack;        // top of stack
extern uint32_t _sdata;         // .data start in RAM
extern uint32_t _edata;         // .data end in RAM
extern uint32_t _sidata;        // .data initial values sitting in flash
extern uint32_t _sbss;          // .bss start
extern uint32_t _ebss;          // .bss end

/* forward declarations */

void Reset_Handler(void);
void Default_Handler(void);
void USART1_IRQHandler(void);   // lives in uart.c

extern int main(void);

/* catch all for interrupts we dont use */

void Default_Handler(void) {
    // just hang here, easy to spot in a debugger
    while (1) {}
}

/* vector table (sits at 0x00000000 in flash, hardware expects it there) */

// cortex M3 on stm32f103 has up to 68 IRQs
// we only fill what we need and point everything else at the default handler
__attribute__((section(".isr_vector")))
const void *vector_table[] = {
    &_estack,                   // initial stack pointer
    Reset_Handler,              // reset
    Default_Handler,            // NMI
    Default_Handler,            // HardFault
    Default_Handler,            // MemManage
    Default_Handler,            // BusFault
    Default_Handler,            // UsageFault
    0, 0, 0, 0,                 // reserved slots
    Default_Handler,            // SVCall
    Default_Handler,            // DebugMonitor
    0,                          // reserved
    Default_Handler,            // PendSV
    Default_Handler,            // SysTick
    // IRQ 0 thru 36: all go to default handler
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler,
    // IRQ 37 = USART1, this one actually does something
    USART1_IRQHandler,
};

/* reset handler: copy .data, zero .bss, jump to main */

void Reset_Handler(void) {
    // copy initialized globals from flash into RAM
    uint32_t *src = &_sidata;
    uint32_t *dst = &_sdata;
    while (dst < &_edata) {
        *dst++ = *src++;
    }

    // zero out BSS section
    dst = &_sbss;
    while (dst < &_ebss) {
        *dst++ = 0;
    }

    main();

    // main shouldnt return but just in case
    while (1) {}
}
