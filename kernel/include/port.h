#ifndef PORT_H
#define PORT_H

#include <stdint.h>
#include <stdbool.h>
#include "rtos_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Forward declaration */
struct rtos_tcb;

/* Port Lifecycle */
void port_init(void);
void port_start_scheduler(void);

/* Task Context Setup & Teardown */
rtos_status_t port_task_context_create(struct rtos_tcb *tcb);
void          port_task_context_destroy(struct rtos_tcb *tcb);

/* Context Switching */
void port_switch_context(struct rtos_tcb *old_tcb, struct rtos_tcb *new_tcb);

/* Critical Section & Interrupt Control */
void port_enter_critical(void);
void port_exit_critical(void);

/* Low-power Idle Hook */
void port_idle_wait(void);

#ifdef __cplusplus
}
#endif

#endif /* PORT_H */
