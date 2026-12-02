#include <string.h>
#include <stdio.h>
#include "rtos.h"
#include "kernel_internal.h"
#include "port.h"

/* Global Kernel Variables */
volatile uint32_t   g_tick_count = 0;
volatile bool       g_scheduler_running = false;
rtos_tcb_t         *g_current_task = NULL;
rtos_tcb_t          g_tasks[RTOS_CONFIG_MAX_TASKS];
uint32_t            g_task_count = 0;

static rtos_tcb_t  *s_idle_task = NULL;
static uint32_t     s_last_scheduled_index = 0;

/* Idle task implementation */
static void prv_idle_task(void *arg) {
    (void)arg;
    while (1) {
        port_idle_wait();
        rtos_yield();
    }
}

rtos_status_t rtos_init(void) {
    port_enter_critical();

    g_tick_count = 0;
    g_scheduler_running = false;
    g_current_task = NULL;
    g_task_count = 0;
    s_last_scheduled_index = 0;

    memset(g_tasks, 0, sizeof(g_tasks));
    for (uint32_t i = 0; i < RTOS_CONFIG_MAX_TASKS; i++) {
        g_tasks[i].allocated = false;
        g_tasks[i].state = RTOS_TASK_TERMINATED;
    }

    port_init();

    /* Create the system idle task at priority 0 */
    rtos_status_t status = rtos_task_create(&s_idle_task,
                                           "IDLE",
                                           prv_idle_task,
                                           NULL,
                                           RTOS_PRIO_IDLE,
                                           RTOS_CONFIG_IDLE_STACK_SIZE);

    port_exit_critical();
    return status;
}

void rtos_start(void) {
    port_enter_critical();

    /* Select first task to run */
    g_current_task = kernel_select_highest_ready();
    if (g_current_task != NULL) {
        g_current_task->state = RTOS_TASK_RUNNING;
    }
    g_scheduler_running = true;

    port_exit_critical();

    /* Hand off control to the architecture port */
    port_start_scheduler();
}

rtos_status_t rtos_task_create(rtos_task_t *out_task,
                              const char *name,
                              rtos_task_func_t func,
                              void *arg,
                              uint8_t priority,
                              uint32_t stack_size) {
    if (func == NULL || priority >= RTOS_CONFIG_MAX_PRIORITIES) {
        return RTOS_ERR_PARAM;
    }

    port_enter_critical();

    /* Find a free TCB slot */
    rtos_tcb_t *tcb = NULL;
    for (uint32_t i = 0; i < RTOS_CONFIG_MAX_TASKS; i++) {
        if (!g_tasks[i].allocated) {
            tcb = &g_tasks[i];
            break;
        }
    }

    if (tcb == NULL) {
        port_exit_critical();
        return RTOS_ERR_NOMEM;
    }

    memset(tcb, 0, sizeof(rtos_tcb_t));
    if (name != NULL) {
        strncpy(tcb->name, name, RTOS_CONFIG_TASK_NAME_LEN - 1);
        tcb->name[RTOS_CONFIG_TASK_NAME_LEN - 1] = '\0';
    } else {
        snprintf(tcb->name, sizeof(tcb->name), "Task_%lu", (unsigned long)g_task_count);
    }

    tcb->priority = priority;
    tcb->base_priority = priority;
    tcb->state = RTOS_TASK_READY;
    tcb->func = func;
    tcb->arg = arg;
    tcb->stack_size = (stack_size > 0) ? stack_size : RTOS_CONFIG_DEFAULT_STACK_SIZE;
    tcb->wake_tick = 0;
    tcb->has_timeout = false;
    tcb->blocked_on = NULL;
    tcb->allocated = true;

    /* Initialize port context (POSIX thread or ARM stack frame) */
    if (port_task_context_create(tcb) != RTOS_OK) {
        tcb->allocated = false;
        port_exit_critical();
        return RTOS_ERR_RESOURCE;
    }

    g_task_count++;

    if (out_task != NULL) {
        *out_task = tcb;
    }

    /* Preempt current running task if new task has higher priority */
    if (g_scheduler_running && g_current_task != NULL && priority > g_current_task->priority) {
        kernel_schedule();
    }

    port_exit_critical();
    return RTOS_OK;
}

void rtos_task_delete(rtos_task_t task) {
    port_enter_critical();

    rtos_tcb_t *tcb = (task != NULL) ? task : g_current_task;
    if (tcb == NULL || !tcb->allocated) {
        port_exit_critical();
        return;
    }

    tcb->state = RTOS_TASK_TERMINATED;
    port_task_context_destroy(tcb);
    tcb->allocated = false;

    if (g_task_count > 0) {
        g_task_count--;
    }

    if (tcb == g_current_task && g_scheduler_running) {
        kernel_schedule();
    }

    port_exit_critical();
}

void rtos_task_suspend(rtos_task_t task) {
    port_enter_critical();

    rtos_tcb_t *tcb = (task != NULL) ? task : g_current_task;
    if (tcb != NULL && tcb->allocated && tcb->state != RTOS_TASK_TERMINATED) {
        tcb->state = RTOS_TASK_SUSPENDED;
        if (tcb == g_current_task && g_scheduler_running) {
            kernel_schedule();
        }
    }

    port_exit_critical();
}

void rtos_task_resume(rtos_task_t task) {
    if (task == NULL) return;

    port_enter_critical();
    if (task->allocated && task->state == RTOS_TASK_SUSPENDED) {
        task->state = RTOS_TASK_READY;
        if (g_scheduler_running && g_current_task != NULL && task->priority > g_current_task->priority) {
            kernel_schedule();
        }
    }
    port_exit_critical();
}

void rtos_delay_ticks(uint32_t ticks) {
    if (ticks == 0 || !g_scheduler_running || g_current_task == NULL) {
        return;
    }

    port_enter_critical();
    g_current_task->state = RTOS_TASK_BLOCKED;
    g_current_task->wake_tick = g_tick_count + ticks;
    g_current_task->has_timeout = true;
    g_current_task->blocked_on = NULL;

    kernel_schedule();
    port_exit_critical();
}

void rtos_delay_ms(uint32_t ms) {
    uint32_t ticks = rtos_ms_to_ticks(ms);
    if (ticks == 0) {
        ticks = 1;
    }
    rtos_delay_ticks(ticks);
}

void rtos_yield(void) {
    if (!g_scheduler_running || g_current_task == NULL) {
        return;
    }

    port_enter_critical();
    if (g_current_task->state == RTOS_TASK_RUNNING) {
        g_current_task->state = RTOS_TASK_READY;
    }
    kernel_schedule();
    port_exit_critical();
}

uint32_t rtos_get_tick_count(void) {
    return g_tick_count;
}

uint32_t rtos_ms_to_ticks(uint32_t ms) {
    return (uint32_t)(((uint64_t)ms * RTOS_CONFIG_TICK_RATE_HZ) / 1000U);
}

uint32_t rtos_ticks_to_ms(uint32_t ticks) {
    return (uint32_t)(((uint64_t)ticks * 1000U) / RTOS_CONFIG_TICK_RATE_HZ);
}

rtos_task_t rtos_task_get_current(void) {
    return g_current_task;
}

const char* rtos_task_get_name(rtos_task_t task) {
    rtos_tcb_t *tcb = (task != NULL) ? task : g_current_task;
    return (tcb != NULL) ? tcb->name : "NULL";
}

uint8_t rtos_task_get_priority(rtos_task_t task) {
    rtos_tcb_t *tcb = (task != NULL) ? task : g_current_task;
    return (tcb != NULL) ? tcb->priority : 0;
}

rtos_status_t rtos_task_set_priority(rtos_task_t task, uint8_t new_priority) {
    if (new_priority >= RTOS_CONFIG_MAX_PRIORITIES) {
        return RTOS_ERR_PARAM;
    }

    port_enter_critical();
    rtos_tcb_t *tcb = (task != NULL) ? task : g_current_task;
    if (tcb == NULL || !tcb->allocated) {
        port_exit_critical();
        return RTOS_ERR_NOT_FOUND;
    }

    tcb->priority = new_priority;
    tcb->base_priority = new_priority;

    if (g_scheduler_running) {
        kernel_schedule();
    }

    port_exit_critical();
    return RTOS_OK;
}

/* =========================================================================
 * Scheduler Core Logic
 * ========================================================================= */

rtos_tcb_t* kernel_select_highest_ready(void) {
    uint8_t highest_prio = 0;
    bool found = false;

    /* First pass: find the highest ready priority */
    for (uint32_t i = 0; i < RTOS_CONFIG_MAX_TASKS; i++) {
        rtos_tcb_t *t = &g_tasks[i];
        if (t->allocated && (t->state == RTOS_TASK_READY || t->state == RTOS_TASK_RUNNING)) {
            if (!found || t->priority > highest_prio) {
                highest_prio = t->priority;
                found = true;
            }
        }
    }

    if (!found) {
        return s_idle_task;
    }

    /* Second pass: select task with round-robin among equal priority */
#if (RTOS_CONFIG_TIME_SLICING == 1)
    uint32_t start_idx = (s_last_scheduled_index + 1) % RTOS_CONFIG_MAX_TASKS;
    for (uint32_t count = 0; count < RTOS_CONFIG_MAX_TASKS; count++) {
        uint32_t idx = (start_idx + count) % RTOS_CONFIG_MAX_TASKS;
        rtos_tcb_t *t = &g_tasks[idx];
        if (t->allocated && (t->state == RTOS_TASK_READY || t->state == RTOS_TASK_RUNNING)) {
            if (t->priority == highest_prio) {
                s_last_scheduled_index = idx;
                return t;
            }
        }
    }
#else
    for (uint32_t i = 0; i < RTOS_CONFIG_MAX_TASKS; i++) {
        rtos_tcb_t *t = &g_tasks[i];
        if (t->allocated && (t->state == RTOS_TASK_READY || t->state == RTOS_TASK_RUNNING)) {
            if (t->priority == highest_prio) {
                return t;
            }
        }
    }
#endif

    return s_idle_task;
}

void kernel_schedule(void) {
    if (!g_scheduler_running) {
        return;
    }

    rtos_tcb_t *prev = g_current_task;
    rtos_tcb_t *next = kernel_select_highest_ready();

    if (next == NULL) {
        next = s_idle_task;
    }

    if (prev != NULL && prev->state == RTOS_TASK_RUNNING && prev != next) {
        prev->state = RTOS_TASK_READY;
    }

    if (next != NULL) {
        next->state = RTOS_TASK_RUNNING;
    }

    g_current_task = next;

    if (prev != next) {
        port_switch_context(prev, next);
    }
}

void kernel_tick_step(void) {
    port_enter_critical();

    g_tick_count++;

    /* Evaluate all blocked tasks for timeouts */
    bool unblocked_any = false;
    for (uint32_t i = 0; i < RTOS_CONFIG_MAX_TASKS; i++) {
        rtos_tcb_t *t = &g_tasks[i];
        if (t->allocated && t->state == RTOS_TASK_BLOCKED) {
            if (t->has_timeout && (int32_t)(g_tick_count - t->wake_tick) >= 0) {
                t->state = RTOS_TASK_READY;
                t->has_timeout = false;
                t->blocked_on = NULL;
                unblocked_any = true;
            }
        }
    }

    /* Check if context switch is needed (preemption or time-slicing) */
    if (g_scheduler_running) {
        rtos_tcb_t *highest = kernel_select_highest_ready();
        if (highest != NULL && (highest != g_current_task || unblocked_any)) {
            kernel_schedule();
        }
    }

    port_exit_critical();
}

void kernel_wake_blocked_on(void *resource, bool unblock_one_only) {
    if (resource == NULL) return;

    rtos_tcb_t *highest_waiter = NULL;

    for (uint32_t i = 0; i < RTOS_CONFIG_MAX_TASKS; i++) {
        rtos_tcb_t *t = &g_tasks[i];
        if (t->allocated && t->state == RTOS_TASK_BLOCKED && t->blocked_on == resource) {
            if (unblock_one_only) {
                if (highest_waiter == NULL || t->priority > highest_waiter->priority) {
                    highest_waiter = t;
                }
            } else {
                t->state = RTOS_TASK_READY;
                t->has_timeout = false;
                t->blocked_on = NULL;
            }
        }
    }

    if (unblock_one_only && highest_waiter != NULL) {
        highest_waiter->state = RTOS_TASK_READY;
        highest_waiter->has_timeout = false;
        highest_waiter->blocked_on = NULL;
    }
}
