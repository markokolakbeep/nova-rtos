#include <stdlib.h>
#include <string.h>
#include "rtos.h"
#include "kernel_internal.h"
#include "port.h"

static rtos_mutex_internal_t s_mutexes[RTOS_CONFIG_MAX_MUTEXES];

rtos_status_t rtos_mutex_create(rtos_mutex_t *out_mutex) {
    if (out_mutex == NULL) {
        return RTOS_ERR_PARAM;
    }

    port_enter_critical();

    rtos_mutex_internal_t *m = NULL;
    for (uint32_t i = 0; i < RTOS_CONFIG_MAX_MUTEXES; i++) {
        if (!s_mutexes[i].allocated) {
            m = &s_mutexes[i];
            break;
        }
    }

    if (m == NULL) {
        port_exit_critical();
        return RTOS_ERR_NOMEM;
    }

    m->locked = false;
    m->owner = NULL;
    m->recursion_count = 0;
    m->allocated = true;

    *out_mutex = (rtos_mutex_t)m;

    port_exit_critical();
    return RTOS_OK;
}

void rtos_mutex_delete(rtos_mutex_t mutex) {
    if (mutex == NULL) return;

    port_enter_critical();
    rtos_mutex_internal_t *m = (rtos_mutex_internal_t *)mutex;
    if (m->allocated) {
        m->allocated = false;
        m->locked = false;
        m->owner = NULL;
        kernel_wake_blocked_on(mutex, false);
        if (g_scheduler_running) {
            kernel_schedule();
        }
    }
    port_exit_critical();
}

rtos_status_t rtos_mutex_lock(rtos_mutex_t mutex, uint32_t timeout_ms) {
    if (mutex == NULL) {
        return RTOS_ERR_PARAM;
    }

    rtos_mutex_internal_t *m = (rtos_mutex_internal_t *)mutex;
    uint32_t start_tick = g_tick_count;
    uint32_t wait_ticks = rtos_ms_to_ticks(timeout_ms);

    while (1) {
        port_enter_critical();

        if (!m->allocated) {
            port_exit_critical();
            return RTOS_ERR_STATE;
        }

        /* If unlocked, take it immediately */
        if (!m->locked) {
            m->locked = true;
            m->owner = g_current_task;
            m->recursion_count = 1;
            port_exit_critical();
            return RTOS_OK;
        }

        /* If already held by the calling task (recursive lock) */
        if (m->owner == g_current_task) {
            m->recursion_count++;
            port_exit_critical();
            return RTOS_OK;
        }

        /* Priority Inheritance: elevate owner's priority if calling task is higher */
        if (m->owner != NULL && g_current_task != NULL) {
            if (g_current_task->priority > m->owner->priority) {
                m->owner->priority = g_current_task->priority;
            }
        }

        if (timeout_ms == RTOS_NO_WAIT || !g_scheduler_running) {
            port_exit_critical();
            return RTOS_ERR_TIMEOUT;
        }

        if (timeout_ms != RTOS_WAIT_FOREVER) {
            uint32_t elapsed = g_tick_count - start_tick;
            if (elapsed >= wait_ticks) {
                port_exit_critical();
                return RTOS_ERR_TIMEOUT;
            }
        }

        /* Block task on this mutex */
        g_current_task->state = RTOS_TASK_BLOCKED;
        g_current_task->blocked_on = mutex;
        if (timeout_ms != RTOS_WAIT_FOREVER) {
            g_current_task->has_timeout = true;
            g_current_task->wake_tick = start_tick + wait_ticks;
        } else {
            g_current_task->has_timeout = false;
        }

        kernel_schedule();
        port_exit_critical();
    }
}

rtos_status_t rtos_mutex_unlock(rtos_mutex_t mutex) {
    if (mutex == NULL) {
        return RTOS_ERR_PARAM;
    }

    port_enter_critical();
    rtos_mutex_internal_t *m = (rtos_mutex_internal_t *)mutex;

    if (!m->allocated || !m->locked || m->owner != g_current_task) {
        port_exit_critical();
        return RTOS_ERR_RESOURCE;
    }

    m->recursion_count--;
    if (m->recursion_count > 0) {
        port_exit_critical();
        return RTOS_OK;
    }

    /* Restore owner's base priority after priority inheritance */
    if (m->owner != NULL) {
        m->owner->priority = m->owner->base_priority;
    }

    m->locked = false;
    m->owner = NULL;

    /* Wake up the highest priority task waiting for this mutex */
    kernel_wake_blocked_on(mutex, true);

    if (g_scheduler_running) {
        kernel_schedule();
    }

    port_exit_critical();
    return RTOS_OK;
}
