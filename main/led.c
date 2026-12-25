#include "driver/gpio.h"
#include "sdkconfig.h"
#include "nodes.h"

static int s_on;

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
