#ifndef KERNEL_INTERNAL_H
#define KERNEL_INTERNAL_H

#include "rtos_config.h"
#include "rtos_types.h"
#include "port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Task Control Block */
typedef struct rtos_tcb {
    char                name[RTOS_CONFIG_TASK_NAME_LEN];
    uint8_t             priority;
    uint8_t             base_priority;          /* Priority before inheritance */
    rtos_task_state_t   state;
    uint32_t            wake_tick;              /* System tick when sleep/wait expires */
    bool                has_timeout;
    void                *blocked_on;            /* Pointer to queue/mutex blocking task */

    rtos_task_func_t    func;
    void                *arg;
    uint32_t            stack_size;
    void                *stack_ptr;

    /* Architecture port private data pointer */
    void                *port_handle;

    bool                allocated;
} rtos_tcb_t;

/* Queue Internal Structure */
typedef struct rtos_queue {
    uint8_t             *buffer;
    uint32_t            capacity;
    uint32_t            item_size;
    uint32_t            head;
    uint32_t            tail;
    uint32_t            count;
    bool                allocated;
} rtos_queue_internal_t;

/* Mutex Internal Structure */
typedef struct rtos_mutex {
    bool                locked;
    rtos_tcb_t          *owner;
    uint32_t            recursion_count;
    bool                allocated;
} rtos_mutex_internal_t;

/* Semaphore Internal Structure */
typedef struct rtos_sem {
    uint32_t            count;
    uint32_t            max_count;
    bool                allocated;
} rtos_sem_internal_t;

/* Global Kernel State */
extern volatile uint32_t        g_tick_count;
extern volatile bool            g_scheduler_running;
extern rtos_tcb_t              *g_current_task;
extern rtos_tcb_t               g_tasks[RTOS_CONFIG_MAX_TASKS];
extern uint32_t                 g_task_count;

/* Kernel Scheduler Functions */
void kernel_schedule(void);
void kernel_tick_step(void);
void kernel_wake_blocked_on(void *resource, bool unblock_one_only);
rtos_tcb_t* kernel_select_highest_ready(void);

#ifdef __cplusplus
}
#endif

#endif /* KERNEL_INTERNAL_H */
