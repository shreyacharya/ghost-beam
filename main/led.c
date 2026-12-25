#include "led.h"

#include <stdatomic.h>
#include <stdbool.h>

#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static int s_on;
static int s_gpio = -1;
static atomic_int s_base = GB_LED_IDLE;
static _Atomic int64_t s_crossing_until_us;

void led_init(void)
{
    const gpio_num_t led = (gpio_num_t)CONFIG_GB_LED_GPIO;
    gpio_reset_pin(led);
    gpio_set_direction(led, GPIO_MODE_OUTPUT);
    gpio_set_level(led, 0);
}

void led_toggle(void)
{
    s_on = !s_on;
    gpio_set_level((gpio_num_t)CONFIG_GB_LED_GPIO, s_on);
}

void gb_led_set_base(gb_led_pattern_t p) { atomic_store(&s_base, (int)p); }

void gb_led_flash_crossing(void) { atomic_store(&s_crossing_until_us, esp_timer_get_time() + 500000); }

/* LED level for pattern p at time t_ms. */
static bool level(gb_led_pattern_t p, uint32_t t_ms)
{
    switch (p) {
    case GB_LED_ARMED: return t_ms % 2000 < 50;
    case GB_LED_EXIT_DELAY: return t_ms % 500 < 250;
    case GB_LED_CALIBRATING: return t_ms % 1000 < 500;
    case GB_LED_CROSSING: return true;
    case GB_LED_OBSTRUCTED: return t_ms % 200 < 100;
    case GB_LED_LINK_LOST: {
        const uint32_t ph = t_ms % 1000;
        return ph < 100 || (ph >= 200 && ph < 300);
    }
    default: return false;
    }
}

static void led_task(void *arg)
{
    (void)arg;
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        const int64_t now = esp_timer_get_time();
        gb_led_pattern_t p = (gb_led_pattern_t)atomic_load(&s_base);
        if (now < atomic_load(&s_crossing_until_us) && GB_LED_CROSSING > p) {
            p = GB_LED_CROSSING;
        }
        gpio_set_level((gpio_num_t)s_gpio, level(p, (uint32_t)(now / 1000)));
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(25));
    }
}

void gb_led_start(int gpio)
{
    s_gpio = gpio;
    gpio_reset_pin((gpio_num_t)gpio);
    gpio_set_direction((gpio_num_t)gpio, GPIO_MODE_OUTPUT);
    gpio_set_level((gpio_num_t)gpio, 0);
    xTaskCreate(led_task, "led", 2048, NULL, 3, NULL);
}
