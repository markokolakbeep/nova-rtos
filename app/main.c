#include <stdio.h>
#include <stdlib.h>
#ifndef __arm__
#include <signal.h>
#endif
#include "rtos.h"
#include "bsp.h"
#include "tasks_demo.h"

#ifndef __arm__
static void handle_sigint(int sig) {
    (void)sig;
    printf("\n\033[1;33m[NovaRTOS] Termination signal received. Exiting...\033[0m\n");
    exit(0);
}
#endif

int main(void) {
#ifndef __arm__
    signal(SIGINT, handle_sigint);
#endif

    printf("\n");
    printf("\033[1;36m=====================================================\033[0m\n");
    printf("\033[1;36m           NovaRTOS v1.0.0                              \033[0m\n");
    printf("\033[1;36m       Preemptive Real-Time Operating System       \033[0m\n");
    printf("\033[1;36m=====================================================\033[0m\n");
    printf(" Tick Rate       : %u Hz (%u ms/tick)\n",
           RTOS_CONFIG_TICK_RATE_HZ, 1000 / RTOS_CONFIG_TICK_RATE_HZ);
    printf(" Max Priorities  : %u\n", RTOS_CONFIG_MAX_PRIORITIES);
    printf(" Max Tasks       : %u\n", RTOS_CONFIG_MAX_TASKS);
    printf(" Time Slicing    : %s\n", RTOS_CONFIG_TIME_SLICING ? "Enabled" : "Disabled");
    printf(" Press Ctrl+C to terminate execution at any time.\n\n");

    /* Initialize hardware/simulator drivers */
    bsp_init();

    /* Initialize the RTOS kernel */
    rtos_status_t status = rtos_init();
    if (status != RTOS_OK) {
        printf("[FATAL] Kernel initialization failed: %d\n", status);
        return 1;
    }

    /* Initialize application tasks, queues, and mutexes */
    status = app_init();
    if (status != RTOS_OK) {
        printf("[FATAL] Application tasks initialization failed: %d\n", status);
        return 1;
    }

    /* Hand over execution to the RTOS scheduler */
    bsp_log("KERNEL", "Starting preemptive scheduler...");
    rtos_start();

    return 0;
}
