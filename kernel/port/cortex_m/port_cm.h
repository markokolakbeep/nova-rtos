#ifndef PORT_CM_H
#define PORT_CM_H

#include <stdint.h>
#include "port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Standard ARM Cortex-M exception handlers required by NovaRTOS */
void SysTick_Handler(void);
void PendSV_Handler(void);
void SVC_Handler(void);

#ifdef __cplusplus
}
#endif

#endif /* PORT_CM_H */
