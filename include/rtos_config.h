#ifndef RTOS_CONFIG_H
#define RTOS_CONFIG_H

#include <stdint.h>

/* RTOS Timing */
#define RTOS_CONFIG_TICK_RATE_HZ        100U       /* 100 Hz = 10 ms per tick */

/* Task limits & scheduling */
#define RTOS_CONFIG_MAX_PRIORITIES      8U         /* Priorities 0 (idle) through 7 (highest) */
#define RTOS_CONFIG_MAX_TASKS           16U        /* Maximum concurrent tasks */
#define RTOS_CONFIG_TASK_NAME_LEN       16U        /* Max length of task name */
#define RTOS_CONFIG_TIME_SLICING        1U         /* 1 = enable round-robin for equal priority */

/* Inter-Process Communication (IPC) limits */
#define RTOS_CONFIG_MAX_QUEUES          16U
#define RTOS_CONFIG_MAX_MUTEXES         16U
#define RTOS_CONFIG_MAX_SEMAPHORES      16U

/* Stack defaults */
#define RTOS_CONFIG_DEFAULT_STACK_SIZE  2048U
#define RTOS_CONFIG_IDLE_STACK_SIZE     1024U

/* Priority Aliases */
#define RTOS_PRIO_IDLE                  0U
#define RTOS_PRIO_LOW                   1U
#define RTOS_PRIO_NORMAL                3U
#define RTOS_PRIO_HIGH                  5U
#define RTOS_PRIO_REALTIME              7U

#endif /* RTOS_CONFIG_H */
