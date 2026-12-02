#ifndef RTOS_H
#define RTOS_H

#include "rtos_config.h"
#include "rtos_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * Kernel Control & Timing API
 * ========================================================================= */

/**
 * @brief Initialize kernel data structures and the idle task.
 */
rtos_status_t rtos_init(void);

/**
 * @brief Start the preemptive multi-tasking scheduler.
 *        Does not return under normal execution.
 */
void rtos_start(void);

/**
 * @brief Get the current system uptime in ticks.
 */
uint32_t rtos_get_tick_count(void);

/**
 * @brief Convert milliseconds to RTOS ticks.
 */
uint32_t rtos_ms_to_ticks(uint32_t ms);

/**
 * @brief Convert RTOS ticks to milliseconds.
 */
uint32_t rtos_ticks_to_ms(uint32_t ticks);

/**
 * @brief Yield remaining CPU time slice to the next ready task.
 */
void rtos_yield(void);

/* =========================================================================
 * Task Management API
 * ========================================================================= */

/**
 * @brief Create a new task and add it to the ready scheduler list.
 *
 * @param out_task   Output handle to the created task (can be NULL if not needed).
 * @param name       Human-readable name of the task.
 * @param func       Task entry function.
 * @param arg        Argument passed to task entry function.
 * @param priority   Priority between 0 (lowest) and RTOS_CONFIG_MAX_PRIORITIES - 1.
 * @param stack_size Stack size in bytes.
 * @return RTOS_OK on success, error code otherwise.
 */
rtos_status_t rtos_task_create(rtos_task_t *out_task,
                              const char *name,
                              rtos_task_func_t func,
                              void *arg,
                              uint8_t priority,
                              uint32_t stack_size);

/**
 * @brief Delete a task and free its resources. If NULL, deletes current task.
 */
void rtos_task_delete(rtos_task_t task);

/**
 * @brief Suspend a task from scheduling.
 */
void rtos_task_suspend(rtos_task_t task);

/**
 * @brief Resume a suspended task.
 */
void rtos_task_resume(rtos_task_t task);

/**
 * @brief Delay the calling task for a number of ticks.
 */
void rtos_delay_ticks(uint32_t ticks);

/**
 * @brief Delay the calling task for a number of milliseconds.
 */
void rtos_delay_ms(uint32_t ms);

/**
 * @brief Retrieve current task handle.
 */
rtos_task_t rtos_task_get_current(void);

/**
 * @brief Query task name.
 */
const char* rtos_task_get_name(rtos_task_t task);

/**
 * @brief Query task priority.
 */
uint8_t rtos_task_get_priority(rtos_task_t task);

/**
 * @brief Set task priority dynamically.
 */
rtos_status_t rtos_task_set_priority(rtos_task_t task, uint8_t new_priority);

/* =========================================================================
 * Queue IPC API
 * ========================================================================= */

/**
 * @brief Create a FIFO message queue.
 *
 * @param out_queue Output pointer for the created queue handle.
 * @param capacity  Maximum number of elements the queue can hold.
 * @param item_size Size of each item in bytes.
 */
rtos_status_t rtos_queue_create(rtos_queue_t *out_queue, uint32_t capacity, uint32_t item_size);

/**
 * @brief Delete a queue and wake up any blocked tasks.
 */
void rtos_queue_delete(rtos_queue_t queue);

/**
 * @brief Send an item into the queue.
 *
 * @param queue      Queue handle.
 * @param item       Pointer to item to copy into queue.
 * @param timeout_ms Timeout in milliseconds (RTOS_NO_WAIT or RTOS_WAIT_FOREVER).
 */
rtos_status_t rtos_queue_send(rtos_queue_t queue, const void *item, uint32_t timeout_ms);

/**
 * @brief Receive an item from the queue.
 *
 * @param queue      Queue handle.
 * @param out_item   Buffer where popped item is copied.
 * @param timeout_ms Timeout in milliseconds.
 */
rtos_status_t rtos_queue_receive(rtos_queue_t queue, void *out_item, uint32_t timeout_ms);

/**
 * @brief Number of items currently queued.
 */
uint32_t rtos_queue_count(rtos_queue_t queue);

/**
 * @brief Number of free slots available in the queue.
 */
uint32_t rtos_queue_spaces(rtos_queue_t queue);

/* =========================================================================
 * Mutex API
 * ========================================================================= */

/**
 * @brief Create a recursive mutex with priority inheritance support.
 */
rtos_status_t rtos_mutex_create(rtos_mutex_t *out_mutex);

/**
 * @brief Delete a mutex.
 */
void rtos_mutex_delete(rtos_mutex_t mutex);

/**
 * @brief Acquire a mutex lock with optional timeout.
 */
rtos_status_t rtos_mutex_lock(rtos_mutex_t mutex, uint32_t timeout_ms);

/**
 * @brief Release a mutex lock.
 */
rtos_status_t rtos_mutex_unlock(rtos_mutex_t mutex);

/* =========================================================================
 * Semaphore API
 * ========================================================================= */

/**
 * @brief Create a counting or binary semaphore.
 */
rtos_status_t rtos_sem_create(rtos_sem_t *out_sem, uint32_t max_count, uint32_t initial_count);

/**
 * @brief Delete a semaphore.
 */
void rtos_sem_delete(rtos_sem_t sem);

/**
 * @brief Wait / decrement semaphore with optional timeout.
 */
rtos_status_t rtos_sem_wait(rtos_sem_t sem, uint32_t timeout_ms);

/**
 * @brief Post / increment semaphore.
 */
rtos_status_t rtos_sem_signal(rtos_sem_t sem);

#ifdef __cplusplus
}
#endif

#endif /* RTOS_H */
