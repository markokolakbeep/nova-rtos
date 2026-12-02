#if defined(__arm__) || defined(__thumb__)

#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include "port.h"
#include "port_cm.h"
#include "kernel_internal.h"
#include "rtos.h"

/* System Control Space (SCS) Registers */
#define NVIC_SYSTICK_CTRL_REG   (*(volatile uint32_t *)0xE000E010)
#define NVIC_SYSTICK_LOAD_REG   (*(volatile uint32_t *)0xE000E014)
#define NVIC_SYSTICK_VAL_REG    (*(volatile uint32_t *)0xE000E018)
#define NVIC_INT_CTRL_REG       (*(volatile uint32_t *)0xE000ED04)
#define NVIC_SHPR3_REG          (*(volatile uint32_t *)0xE000ED20)

#define NVIC_PENDSVSET_BIT      (1UL << 28UL)
#define NVIC_SYSTICK_ENABLE     (1UL << 0UL)
#define NVIC_SYSTICK_INT        (1UL << 1UL)
#define NVIC_SYSTICK_CLKSOURCE  (1UL << 2UL)

/* Context switch tracking */
static rtos_tcb_t * volatile s_switch_from = NULL;
static rtos_tcb_t * volatile s_switch_to = NULL;
static volatile uint32_t s_critical_nesting = 0;

void port_init(void) {
    s_critical_nesting = 0;
    s_switch_from = NULL;
    s_switch_to = NULL;

    /* Set PendSV and SysTick to lowest interrupt priority (0xFF) */
    NVIC_SHPR3_REG |= (0xFFUL << 16) | (0xFFUL << 24);

    /* Configure SysTick for LM3S6965 EVB (12 MHz CPU clock) */
    NVIC_SYSTICK_LOAD_REG = (12000000UL / RTOS_CONFIG_TICK_RATE_HZ) - 1UL;
    NVIC_SYSTICK_VAL_REG = 0UL;
}

void port_start_scheduler(void) {
    s_switch_from = NULL;
    s_switch_to = g_current_task;

    /* Reset Process Stack Pointer to 0 to signal initial task startup */
    __asm volatile ("msr psp, %0" : : "r" (0) : "memory");

    /* Enable SysTick timer */
    NVIC_SYSTICK_CTRL_REG = NVIC_SYSTICK_CLKSOURCE | NVIC_SYSTICK_INT | NVIC_SYSTICK_ENABLE;

    /* Trigger PendSV for initial task dispatch */
    NVIC_INT_CTRL_REG = NVIC_PENDSVSET_BIT;

    /* Enable global interrupts */
    __asm volatile ("cpsie i" : : : "memory");

    /* Sleep main thread while tasks execute in Thread mode via PSP */
    while (1) {
        __asm volatile ("wfi");
    }
}

rtos_status_t port_task_context_create(struct rtos_tcb *tcb) {
    if (tcb == NULL || tcb->stack_size == 0) return RTOS_ERR_PARAM;

    if (tcb->stack_ptr == NULL) {
        tcb->stack_ptr = malloc(tcb->stack_size);
        if (tcb->stack_ptr == NULL) {
            return RTOS_ERR_NOMEM;
        }
    }

    /* Stack grows downward. Align to 8-byte boundary per ARM AAPCS */
    uint32_t *sp = (uint32_t *)((uintptr_t)tcb->stack_ptr + tcb->stack_size);
    sp = (uint32_t *)(((uintptr_t)sp) & ~0x7UL);

    /* Hardware exception frame: xPSR, PC, LR, R12, R3, R2, R1, R0 */
    *(--sp) = (1UL << 24);                                  /* xPSR (Thumb state bit) */
    *(--sp) = ((uint32_t)tcb->func) & ~1UL;                 /* PC: Task entry point (aligned) */
    *(--sp) = ((uint32_t)rtos_task_delete) & ~1UL;          /* LR: Return handler */
    *(--sp) = 0x12121212UL;                                 /* R12 */
    *(--sp) = 0x03030303UL;                   /* R3 */
    *(--sp) = 0x02020202UL;                   /* R2 */
    *(--sp) = 0x01010101UL;                   /* R1 */
    *(--sp) = (uint32_t)tcb->arg;             /* R0: Task parameter */

    /* Software-saved frame: R11 to R4 */
    *(--sp) = 0x11111111UL;                   /* R11 */
    *(--sp) = 0x10101010UL;                   /* R10 */
    *(--sp) = 0x09090909UL;                   /* R9 */
    *(--sp) = 0x08080808UL;                   /* R8 */
    *(--sp) = 0x07070707UL;                   /* R7 */
    *(--sp) = 0x06060606UL;                   /* R6 */
    *(--sp) = 0x05050505UL;                   /* R5 */
    *(--sp) = 0x04040404UL;                   /* R4 */

    tcb->port_handle = (void *)sp;
    return RTOS_OK;
}

void port_task_context_destroy(struct rtos_tcb *tcb) {
    if (tcb != NULL && tcb->stack_ptr != NULL) {
        free(tcb->stack_ptr);
        tcb->stack_ptr = NULL;
    }
}

void port_switch_context(struct rtos_tcb *old_tcb, struct rtos_tcb *new_tcb) {
    s_switch_from = old_tcb;
    s_switch_to = new_tcb;

    /* Trigger PendSV */
    NVIC_INT_CTRL_REG = NVIC_PENDSVSET_BIT;
}

void port_enter_critical(void) {
    __asm volatile ("cpsid i" : : : "memory");
    s_critical_nesting++;
}

void port_exit_critical(void) {
    if (s_critical_nesting > 0) {
        s_critical_nesting--;
        if (s_critical_nesting == 0) {
            __asm volatile ("cpsie i" : : : "memory");
        }
    }
}

void port_idle_wait(void) {
    __asm volatile ("wfi");
}

/* ISR helper functions for PendSV assembly */
void port_save_context(void *sp) {
    if (s_switch_from != NULL) {
        s_switch_from->port_handle = sp;
        s_switch_from = NULL;
    }
}

void* port_restore_context(void) {
    void *sp = NULL;
    if (s_switch_to != NULL) {
        sp = s_switch_to->port_handle;
        s_switch_to = NULL;
    } else if (g_current_task != NULL) {
        sp = g_current_task->port_handle;
    }
    return sp;
}

void SysTick_Handler(void) {
    kernel_tick_step();
}

__attribute__((naked)) void PendSV_Handler(void) {
    __asm volatile (
        " cpsid i                  \n" /* Disable interrupts during context switch */
        " mrs r0, psp              \n" /* Read Process Stack Pointer */
        " cmp r0, #0               \n" /* Is this the initial task startup? */
        " beq 1f                   \n" /* If PSP == 0, skip saving context */
        " stmdb r0!, {r4-r11}      \n" /* Save registers R4-R11 on task stack */
        " push {lr}                \n"
        " bl port_save_context     \n" /* Call C helper: save R0 (SP) to outgoing task */
        " pop {lr}                 \n"
        "1:                        \n"
        " push {lr}                \n"
        " bl port_restore_context  \n" /* Call C helper: return incoming task SP in R0 */
        " pop {lr}                 \n"
        " ldmia r0!, {r4-r11}      \n" /* Restore registers R4-R11 from incoming stack */
        " msr psp, r0              \n" /* Set Process Stack Pointer to incoming SP */
        " cpsie i                  \n" /* Re-enable interrupts */
        " ldr lr, =0xFFFFFFFD      \n" /* Return to Thread Mode, non-floating-point state, PSP */
        " bx lr                    \n"
    );
}

#endif /* defined(__arm__) || defined(__thumb__) */
