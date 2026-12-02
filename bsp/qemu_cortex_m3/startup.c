#include <stdint.h>
#include <stddef.h>
#include <sys/stat.h>

extern uint32_t _estack;
extern uint32_t _sidata;
extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;

extern int main(void);
extern void SysTick_Handler(void);
extern void PendSV_Handler(void);

void Reset_Handler(void) {
    /* Copy .data segment from Flash to RAM */
    uint32_t *p_src = &_sidata;
    uint32_t *p_dst = &_sdata;
    while (p_dst < &_edata) {
        *p_dst++ = *p_src++;
    }

    /* Zero fill the .bss segment in RAM */
    p_dst = &_sbss;
    while (p_dst < &_ebss) {
        *p_dst++ = 0;
    }

    /* Jump to main */
    main();

    /* Hang if main returns */
    while (1) {
        __asm volatile ("wfi");
    }
}

void Default_Handler(void) {
    while (1) {
        __asm volatile ("wfi");
    }
}

void HardFault_Handler(void) {
    /* Print 'H' and hang for quick debug */
    *(volatile uint32_t *)0x4000C000 = 'H';
    *(volatile uint32_t *)0x4000C000 = 'F';
    *(volatile uint32_t *)0x4000C000 = '\n';
    while (1);
}

/* Vector Table */
__attribute__ ((section(".isr_vector"), used))
void (* const g_pfnVectors[])(void) = {
    (void (*)(void))((uint32_t)&_estack), /* Initial Stack Pointer */
    Reset_Handler,                          /* Reset Handler */
    Default_Handler,                        /* NMI Handler */
    HardFault_Handler,                      /* Hard Fault Handler */
    Default_Handler,                        /* MPU Fault Handler */
    Default_Handler,                        /* Bus Fault Handler */
    Default_Handler,                        /* Usage Fault Handler */
    0, 0, 0, 0,                             /* Reserved */
    Default_Handler,                        /* SVCall Handler */
    Default_Handler,                        /* Debug Monitor Handler */
    0,                                      /* Reserved */
    PendSV_Handler,                         /* PendSV Handler */
    SysTick_Handler,                        /* SysTick Handler */
};

/* =========================================================================
 * Minimal Newlib Stubs for Bare-Metal
 * ========================================================================= */

void *_sbrk(ptrdiff_t incr) {
    extern char end; /* Provided by linker script */
    static char *heap_end = &end;
    char *prev_heap_end = heap_end;

    heap_end += incr;
    return (void *)prev_heap_end;
}

int _write(int file, char *ptr, int len) {
    (void)file;
    for (int i = 0; i < len; i++) {
        if (ptr[i] == '\n') {
            while (*(volatile uint32_t *)0x4000C018 & (1UL << 5));
            *(volatile uint32_t *)0x4000C000 = '\r';
        }
        while (*(volatile uint32_t *)0x4000C018 & (1UL << 5));
        *(volatile uint32_t *)0x4000C000 = (uint32_t)ptr[i];
    }
    return len;
}

int _read(int file, char *ptr, int len) {
    (void)file; (void)ptr; (void)len;
    return 0;
}

int _close(int file) {
    (void)file;
    return -1;
}

int _fstat(int file, struct stat *st) {
    (void)file;
    st->st_mode = S_IFCHR;
    return 0;
}

int _isatty(int file) {
    (void)file;
    return 1;
}

int _lseek(int file, int ptr, int dir) {
    (void)file; (void)ptr; (void)dir;
    return 0;
}

void _exit(int status) {
    /* ARM Semihosting call to terminate QEMU */
    register int r0 __asm__("r0") = 0x18; /* angel_SWIreason_ReportException */
    register int r1 __asm__("r1") = (status == 0) ? 0x20026 : 0x20024; /* ADP_Stopped_ApplicationExit */
    __asm volatile ("bkpt 0xab" : : "r"(r0), "r"(r1) : "memory");

    while (1) {
        __asm volatile ("wfi");
    }
}
