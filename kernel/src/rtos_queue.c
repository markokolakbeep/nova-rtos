#include <stdlib.h>
#include <string.h>
#include "rtos.h"
#include "kernel_internal.h"
#include "port.h"

static rtos_queue_internal_t s_queues[RTOS_CONFIG_MAX_QUEUES];
static rtos_sem_internal_t   s_semaphores[RTOS_CONFIG_MAX_SEMAPHORES];

/* =========================================================================
 * Queue Implementation
 * ========================================================================= */

rtos_status_t rtos_queue_create(rtos_queue_t *out_queue, uint32_t capacity, uint32_t item_size) {
    if (out_queue == NULL || capacity == 0 || item_size == 0) {
        return RTOS_ERR_PARAM;
    }

    port_enter_critical();

    rtos_queue_internal_t *q = NULL;
    for (uint32_t i = 0; i < RTOS_CONFIG_MAX_QUEUES; i++) {
        if (!s_queues[i].allocated) {
            q = &s_queues[i];
            break;
        }
    }

    if (q == NULL) {
        port_exit_critical();
        return RTOS_ERR_NOMEM;
    }

    q->buffer = (uint8_t *)malloc(capacity * item_size);
    if (q->buffer == NULL) {
        port_exit_critical();
        return RTOS_ERR_NOMEM;
    }

    q->capacity = capacity;
    q->item_size = item_size;
    q->head = 0;
    q->tail = 0;
    q->count = 0;
    q->allocated = true;

    *out_queue = (rtos_queue_t)q;

    port_exit_critical();
    return RTOS_OK;
}

void rtos_queue_delete(rtos_queue_t queue) {
    if (queue == NULL) return;

    port_enter_critical();
    rtos_queue_internal_t *q = (rtos_queue_internal_t *)queue;
    if (q->allocated) {
        if (q->buffer != NULL) {
            free(q->buffer);
            q->buffer = NULL;
        }
        q->allocated = false;
        kernel_wake_blocked_on(queue, false);
        if (g_scheduler_running) {
            kernel_schedule();
        }
    }
    port_exit_critical();
}

rtos_status_t rtos_queue_send(rtos_queue_t queue, const void *item, uint32_t timeout_ms) {
    if (queue == NULL || item == NULL) {
        return RTOS_ERR_PARAM;
    }

    rtos_queue_internal_t *q = (rtos_queue_internal_t *)queue;
    uint32_t start_tick = g_tick_count;
    uint32_t wait_ticks = rtos_ms_to_ticks(timeout_ms);

    while (1) {
        port_enter_critical();

        if (!q->allocated) {
            port_exit_critical();
            return RTOS_ERR_STATE;
        }

        if (q->count < q->capacity) {
            /* Queue has space: insert item */
            uint8_t *dest = q->buffer + (q->tail * q->item_size);
            memcpy(dest, item, q->item_size);
            q->tail = (q->tail + 1) % q->capacity;
            q->count++;

            /* Wake up any task waiting to receive from this queue */
            kernel_wake_blocked_on(queue, true);
            if (g_scheduler_running) {
                kernel_schedule();
            }

            port_exit_critical();
            return RTOS_OK;
        }

        /* Queue is full */
        if (timeout_ms == RTOS_NO_WAIT || !g_scheduler_running) {
            port_exit_critical();
            return RTOS_ERR_TIMEOUT;
        }

        /* Check timeout expiration */
        if (timeout_ms != RTOS_WAIT_FOREVER) {
            uint32_t elapsed = g_tick_count - start_tick;
            if (elapsed >= wait_ticks) {
                port_exit_critical();
                return RTOS_ERR_TIMEOUT;
            }
        }

        /* Block calling task on queue */
        g_current_task->state = RTOS_TASK_BLOCKED;
        g_current_task->blocked_on = queue;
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

rtos_status_t rtos_queue_receive(rtos_queue_t queue, void *out_item, uint32_t timeout_ms) {
    if (queue == NULL || out_item == NULL) {
        return RTOS_ERR_PARAM;
    }

    rtos_queue_internal_t *q = (rtos_queue_internal_t *)queue;
    uint32_t start_tick = g_tick_count;
    uint32_t wait_ticks = rtos_ms_to_ticks(timeout_ms);

    while (1) {
        port_enter_critical();

        if (!q->allocated) {
            port_exit_critical();
            return RTOS_ERR_STATE;
        }

        if (q->count > 0) {
            /* Item available: extract item */
            uint8_t *src = q->buffer + (q->head * q->item_size);
            memcpy(out_item, src, q->item_size);
            q->head = (q->head + 1) % q->capacity;
            q->count--;

            /* Wake up any task waiting to send to this queue */
            kernel_wake_blocked_on(queue, true);
            if (g_scheduler_running) {
                kernel_schedule();
            }

            port_exit_critical();
            return RTOS_OK;
        }

        /* Queue is empty */
        if (timeout_ms == RTOS_NO_WAIT || !g_scheduler_running) {
            port_exit_critical();
            return RTOS_ERR_TIMEOUT;
        }

        /* Check timeout expiration */
        if (timeout_ms != RTOS_WAIT_FOREVER) {
            uint32_t elapsed = g_tick_count - start_tick;
            if (elapsed >= wait_ticks) {
                port_exit_critical();
                return RTOS_ERR_TIMEOUT;
            }
        }

        /* Block calling task on queue */
        g_current_task->state = RTOS_TASK_BLOCKED;
        g_current_task->blocked_on = queue;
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

uint32_t rtos_queue_count(rtos_queue_t queue) {
    if (queue == NULL) return 0;
    port_enter_critical();
    uint32_t count = ((rtos_queue_internal_t *)queue)->count;
    port_exit_critical();
    return count;
}

uint32_t rtos_queue_spaces(rtos_queue_t queue) {
    if (queue == NULL) return 0;
    port_enter_critical();
    rtos_queue_internal_t *q = (rtos_queue_internal_t *)queue;
    uint32_t spaces = q->capacity - q->count;
    port_exit_critical();
    return spaces;
}

/* =========================================================================
 * Semaphore Implementation
 * ========================================================================= */

rtos_status_t rtos_sem_create(rtos_sem_t *out_sem, uint32_t max_count, uint32_t initial_count) {
    if (out_sem == NULL || max_count == 0 || initial_count > max_count) {
        return RTOS_ERR_PARAM;
    }

    port_enter_critical();

    rtos_sem_internal_t *s = NULL;
    for (uint32_t i = 0; i < RTOS_CONFIG_MAX_SEMAPHORES; i++) {
        if (!s_semaphores[i].allocated) {
            s = &s_semaphores[i];
            break;
        }
    }

    if (s == NULL) {
        port_exit_critical();
        return RTOS_ERR_NOMEM;
    }

    s->count = initial_count;
    s->max_count = max_count;
    s->allocated = true;

    *out_sem = (rtos_sem_t)s;

    port_exit_critical();
    return RTOS_OK;
}

void rtos_sem_delete(rtos_sem_t sem) {
    if (sem == NULL) return;

    port_enter_critical();
    rtos_sem_internal_t *s = (rtos_sem_internal_t *)sem;
    if (s->allocated) {
        s->allocated = false;
        kernel_wake_blocked_on(sem, false);
        if (g_scheduler_running) {
            kernel_schedule();
        }
    }
    port_exit_critical();
}

rtos_status_t rtos_sem_wait(rtos_sem_t sem, uint32_t timeout_ms) {
    if (sem == NULL) return RTOS_ERR_PARAM;

    rtos_sem_internal_t *s = (rtos_sem_internal_t *)sem;
    uint32_t start_tick = g_tick_count;
    uint32_t wait_ticks = rtos_ms_to_ticks(timeout_ms);

    while (1) {
        port_enter_critical();

        if (!s->allocated) {
            port_exit_critical();
            return RTOS_ERR_STATE;
        }

        if (s->count > 0) {
            s->count--;
            port_exit_critical();
            return RTOS_OK;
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

        g_current_task->state = RTOS_TASK_BLOCKED;
        g_current_task->blocked_on = sem;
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

rtos_status_t rtos_sem_signal(rtos_sem_t sem) {
    if (sem == NULL) return RTOS_ERR_PARAM;

    port_enter_critical();
    rtos_sem_internal_t *s = (rtos_sem_internal_t *)sem;
    if (!s->allocated) {
        port_exit_critical();
        return RTOS_ERR_STATE;
    }

    if (s->count < s->max_count) {
        s->count++;
        kernel_wake_blocked_on(sem, true);
        if (g_scheduler_running) {
            kernel_schedule();
        }
        port_exit_critical();
        return RTOS_OK;
    }

    port_exit_critical();
    return RTOS_ERR_RESOURCE;
}
