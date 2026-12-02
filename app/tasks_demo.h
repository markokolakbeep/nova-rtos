#ifndef TASKS_DEMO_H
#define TASKS_DEMO_H

#include <stdint.h>
#include <stdbool.h>
#include "rtos.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Inter-task communication message structure */
typedef struct {
    uint32_t sequence_id;
    uint32_t timestamp_ms;
    float    temperature_c;
    float    humidity_pct;
    float    battery_voltage;
} telemetry_packet_t;

/* Aggregated system statistics */
typedef struct {
    uint32_t packets_produced;
    uint32_t packets_consumed;
    uint32_t alarm_events;
    float    avg_temperature;
} app_stats_t;

/* Global RTOS Primitives */
extern rtos_queue_t g_telemetry_queue;
extern rtos_mutex_t g_stats_mutex;
extern app_stats_t  g_app_stats;

/* Application setup */
rtos_status_t app_init(void);

/* Task functions */
void task_heartbeat(void *arg);
void task_sensor_producer(void *arg);
void task_data_processor(void *arg);
void task_system_monitor(void *arg);

#ifdef __cplusplus
}
#endif

#endif /* TASKS_DEMO_H */
