#include <stdio.h>
#include <stdarg.h>
#include <stdbool.h>
#include "bsp.h"
#include "rtos.h"

/* LM3S6965 UART0 Registers */
#define UART0_DR        (*(volatile uint32_t *)(0x4000C000))
#define UART0_FR        (*(volatile uint32_t *)(0x4000C018))
#define UART_FR_TXFF    (1UL << 5)

static bool s_led_state[BSP_LED_MAX] = {false};

static void uart_putc(char c) {
    if (c == '\n') {
        uart_putc('\r');
    }
    while (UART0_FR & UART_FR_TXFF) {
        /* wait for space in transmit FIFO */
    }
    UART0_DR = (uint32_t)c;
}

static void uart_puts(const char *s) {
    while (*s) {
        uart_putc(*s++);
    }
}

void bsp_init(void) {
    /* Enable UART0, TXE, RXE */
    *(volatile uint32_t *)(0x4000C030) = (1UL << 0) | (1UL << 8) | (1UL << 9);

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

    static uint32_t counter = 0;
    counter++;

    /* Deterministic integer-based sensor variation without needing heavy math lib */
    int32_t step = (int32_t)(counter % 20);
    float offset = (step < 10) ? (float)step * 0.6f : (float)(20 - step) * 0.6f;

    out_data->temperature_c = 24.0f + offset;
    out_data->humidity_pct = 50.0f + offset;
    out_data->battery_voltage = 3.7f - ((float)(counter % 100) * 0.002f);
}

void bsp_log(const char *tag, const char *fmt, ...) {
    char buf[256];
    uint32_t ticks = rtos_get_tick_count();
    uint32_t ms = rtos_ticks_to_ms(ticks);

    int prefix_len = snprintf(buf, sizeof(buf), "\033[36m[%6lu ms]\033[0m \033[1;33m[%-10s]\033[0m ",
                              (unsigned long)ms, tag ? tag : "SYS");

    va_list args;
    va_start(args, fmt);
    vsnprintf(buf + prefix_len, sizeof(buf) - prefix_len, fmt, args);
    va_end(args);

    uart_puts(buf);
    uart_puts("\n");
}
