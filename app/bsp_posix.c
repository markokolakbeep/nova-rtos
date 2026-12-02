#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <math.h>
#include <pthread.h>
#include "bsp.h"
#include "rtos.h"

static bool s_led_state[BSP_LED_MAX] = {false};
static pthread_mutex_t s_log_mutex = PTHREAD_MUTEX_INITIALIZER;

void bsp_init(void) {
    for (int i = 0; i < BSP_LED_MAX; i++) {
        s_led_state[i] = false;
    }
}

void bsp_led_set(bsp_led_t led, bool on) {
    if (led < BSP_LED_MAX) {
        s_led_state[led] = on;
    }
}

void bsp_led_toggle(bsp_led_t led) {
    if (led < BSP_LED_MAX) {
        s_led_state[led] = !s_led_state[led];
    }
}

bool bsp_led_get(bsp_led_t led) {
    if (led < BSP_LED_MAX) {
        return s_led_state[led];
    }
    return false;
}

void bsp_read_sensor(bsp_sensor_data_t *out_data) {
    if (out_data == NULL) return;

    static uint32_t sample_counter = 0;
    sample_counter++;

    /* Generate sinusoidal thermal variation with noise */
    float wave = sinf((float)sample_counter * 0.15f);
    out_data->temperature_c = 24.5f + (wave * 5.0f);
    out_data->humidity_pct = 50.0f + (cosf((float)sample_counter * 0.1f) * 10.0f);
    out_data->battery_voltage = 3.7f - ((float)(sample_counter % 500) * 0.001f);
}

void bsp_log(const char *tag, const char *fmt, ...) {
    pthread_mutex_lock(&s_log_mutex);

    uint32_t ticks = rtos_get_tick_count();
    uint32_t ms = rtos_ticks_to_ms(ticks);

    /* Formatted prefix with timestamp and tag */
    printf("\033[36m[%6u ms]\033[0m \033[1;33m[%-10s]\033[0m ", ms, tag ? tag : "SYS");

    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);

    printf("\n");
    fflush(stdout);

    pthread_mutex_unlock(&s_log_mutex);
}
