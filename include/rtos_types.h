#ifndef RTOS_TYPES_H
#define RTOS_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Return status codes */
typedef enum {
    RTOS_OK = 0,
    RTOS_ERR_PARAM,
    RTOS_ERR_NOMEM,
    RTOS_ERR_TIMEOUT,
    RTOS_ERR_RESOURCE,
    RTOS_ERR_NOT_FOUND,
    RTOS_ERR_STATE
} rtos_status_t;

/* Task execution states */
typedef enum {
    RTOS_TASK_READY = 0,
    RTOS_TASK_RUNNING,
    RTOS_TASK_BLOCKED,
    RTOS_TASK_SUSPENDED,
    RTOS_TASK_TERMINATED
} rtos_task_state_t;

/* Timeout constants */
#define RTOS_WAIT_FOREVER       0xFFFFFFFFU
#define RTOS_NO_WAIT            0x00000000U

/* Opaque object handles */
typedef struct rtos_tcb*        rtos_task_t;
typedef struct rtos_queue*      rtos_queue_t;
typedef struct rtos_mutex*      rtos_mutex_t;
typedef struct rtos_sem*        rtos_sem_t;

/* Task entry function pointer */
typedef void (*rtos_task_func_t)(void *arg);

#ifdef __cplusplus
}
#endif

#endif /* RTOS_TYPES_H */
