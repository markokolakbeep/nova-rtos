#ifndef BSP_H
#define BSP_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Virtual or Hardware LED IDs */
typedef enum {
    BSP_LED_HEARTBEAT = 0,
    BSP_LED_COMM,
    BSP_LED_ALARM,
    BSP_LED_MAX
} bsp_led_t;

/* Initialization */
void bsp_init(void);

/* LED / GPIO abstractions */
void bsp_led_set(bsp_led_t led, bool on);
void bsp_led_toggle(bsp_led_t led);
bool bsp_led_get(bsp_led_t led);

/* Simulated sensor readings */
typedef struct {
    float temperature_c;
    float humidity_pct;
    float battery_voltage;
} bsp_sensor_data_t;

void bsp_read_sensor(bsp_sensor_data_t *out_data);

/* Thread-safe styled logger */
void bsp_log(const char *tag, const char *fmt, ...);

#ifdef __cplusplus
}
#endif

#endif /* BSP_H */
