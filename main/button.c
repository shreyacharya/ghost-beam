#include "button.h"

#include "driver/gpio.h"

#define DEBOUNCE_MS 50u
#define BOOT_IGNORE_MS 1000u

static gpio_num_t s_gpio;
static int s_stable = 1;     /* released */
static int s_last_raw = 1;
static uint64_t s_raw_since_ms;

void gb_button_init(int gpio)
{
    s_gpio = (gpio_num_t)gpio;
    gpio_reset_pin(s_gpio);
    gpio_set_direction(s_gpio, GPIO_MODE_INPUT);
    gpio_set_pull_mode(s_gpio, GPIO_PULLUP_ONLY);
}

bool gb_button_pressed(uint64_t now_ms)
{
    const int raw = gpio_get_level(s_gpio);
    if (raw != s_last_raw) {
        s_last_raw = raw;
        s_raw_since_ms = now_ms;
        return false;
    }
    if (raw == s_stable || now_ms - s_raw_since_ms < DEBOUNCE_MS) {
        return false;
    }
    s_stable = raw;
    return raw == 0 && now_ms >= BOOT_IGNORE_MS; /* a press = settled low */
}
