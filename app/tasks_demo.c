#include <stdio.h>
#include <string.h>
#include "tasks_demo.h"
#include "bsp.h"

rtos_queue_t g_telemetry_queue = NULL;
rtos_mutex_t g_stats_mutex = NULL;
app_stats_t  g_app_stats = {0};

rtos_status_t app_init(void) {
    /* Initialize Queue for up to 8 telemetry packets */
    rtos_status_t status = rtos_queue_create(&g_telemetry_queue, 8, sizeof(telemetry_packet_t));
    if (status != RTOS_OK) {
        return status;
    }

    /* Initialize Mutex for protecting shared stats */
    status = rtos_mutex_create(&g_stats_mutex);
    if (status != RTOS_OK) {
        return status;
    }

    memset(&g_app_stats, 0, sizeof(app_stats_t));

    /* Create Application Tasks */
    rtos_task_create(NULL, "Heartbeat", task_heartbeat, NULL, RTOS_PRIO_LOW, 1024);
    rtos_task_create(NULL, "SensorProd", task_sensor_producer, NULL, RTOS_PRIO_NORMAL, 2048);
    rtos_task_create(NULL, "DataProc", task_data_processor, NULL, RTOS_PRIO_HIGH, 2048);
    rtos_task_create(NULL, "Monitor", task_system_monitor, NULL, RTOS_PRIO_LOW, 2048);

    return RTOS_OK;
}

/* =========================================================================
 * Task 1: Periodic Heartbeat / LED Toggle (Priority: LOW)
 * ========================================================================= */
void task_heartbeat(void *arg) {
    (void)arg;
    bsp_log("HEARTBEAT", "Heartbeat task started (500 ms period)");

    while (1) {
        bsp_led_toggle(BSP_LED_HEARTBEAT);
        bsp_log("HEARTBEAT", "Pulse [LED State: %s]",
                bsp_led_get(BSP_LED_HEARTBEAT) ? "ON " : "OFF");
        rtos_delay_ms(500);
    }
}

/* =========================================================================
 * Task 2: Sensor Producer Task (Priority: NORMAL)
 * Reads simulated hardware sensor and sends data packet to queue
 * ========================================================================= */
void task_sensor_producer(void *arg) {
    (void)arg;
    uint32_t seq = 0;
    bsp_log("SENSOR", "Sensor producer task active (250 ms period)");

    while (1) {
        bsp_sensor_data_t raw;
        bsp_read_sensor(&raw);

        telemetry_packet_t packet;
        packet.sequence_id = ++seq;
        packet.timestamp_ms = rtos_ticks_to_ms(rtos_get_tick_count());
        packet.temperature_c = raw.temperature_c;
        packet.humidity_pct = raw.humidity_pct;
        packet.battery_voltage = raw.battery_voltage;

        /* Send to queue with 50 ms timeout */
        rtos_status_t res = rtos_queue_send(g_telemetry_queue, &packet, 50);
        if (res == RTOS_OK) {
            bsp_log("SENSOR", "Sent Packet #%u [Temp: %.1f C, Hum: %.1f%%]",
                    packet.sequence_id, packet.temperature_c, packet.humidity_pct);

            rtos_mutex_lock(g_stats_mutex, RTOS_WAIT_FOREVER);
            g_app_stats.packets_produced++;
            rtos_mutex_unlock(g_stats_mutex);
        } else {
            bsp_log("SENSOR", "Queue full, packet #%u dropped", packet.sequence_id);
        }

        rtos_delay_ms(250);
    }
}

/* =========================================================================
 * Task 3: Data Processing Task (Priority: HIGH)
 * Consumes telemetry from queue, calculates running average, triggers alarms
 * ========================================================================= */
void task_data_processor(void *arg) {
    (void)arg;
    bsp_log("PROCESSOR", "Data processor task waiting on queue...");

    float rolling_sum = 0.0f;
    uint32_t count = 0;

    while (1) {
        telemetry_packet_t packet;

        /* Wait up to 1000 ms for incoming telemetry */
        rtos_status_t res = rtos_queue_receive(g_telemetry_queue, &packet, 1000);
        if (res == RTOS_OK) {
            count++;
            rolling_sum += packet.temperature_c;
            float current_avg = rolling_sum / (float)count;

            bool overtemp_alarm = (packet.temperature_c > 28.0f);
            bsp_led_set(BSP_LED_ALARM, overtemp_alarm);

            if (overtemp_alarm) {
                bsp_log("ALARM", "\033[1;31mHIGH TEMP WARNING! %.1f C (threshold 28.0 C)\033[0m",
                        packet.temperature_c);
            }

            /* Thread-safe stats update */
            rtos_mutex_lock(g_stats_mutex, RTOS_WAIT_FOREVER);
            g_app_stats.packets_consumed++;
            g_app_stats.avg_temperature = current_avg;
            if (overtemp_alarm) {
                g_app_stats.alarm_events++;
            }
            rtos_mutex_unlock(g_stats_mutex);

        } else if (res == RTOS_ERR_TIMEOUT) {
            bsp_log("PROCESSOR", "Queue idle timeout (no sensor packets in 1000 ms)");
        }
    }
}

/* =========================================================================
 * Task 4: System Monitor Task (Priority: LOW)
 * Periodically prints summary statistics of the RTOS runtime
 * ========================================================================= */
void task_system_monitor(void *arg) {
    (void)arg;

    while (1) {
        rtos_delay_ms(2000);

        rtos_mutex_lock(g_stats_mutex, RTOS_WAIT_FOREVER);
        app_stats_t snapshot = g_app_stats;
        rtos_mutex_unlock(g_stats_mutex);

        uint32_t queued_msgs = rtos_queue_count(g_telemetry_queue);
        uint32_t free_slots = rtos_queue_spaces(g_telemetry_queue);

        bsp_log("MONITOR", "\033[1;32m[Telemetry Stats]\033[0m Sent: %u | Processed: %u | Alarms: %u | Avg Temp: %.1f C | Q-Occupancy: [%u/8]",
                snapshot.packets_produced,
                snapshot.packets_consumed,
                snapshot.alarm_events,
                snapshot.avg_temperature,
                queued_msgs);
        (void)free_slots;
    }
}
