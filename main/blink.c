#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "nodes.h"

void blink_forever(void)
{
    const gpio_num_t led = (gpio_num_t)CONFIG_GB_LED_GPIO;
    gpio_reset_pin(led);
    gpio_set_direction(led, GPIO_MODE_OUTPUT);
    for (int on = 1;; on = !on) {
        gpio_set_level(led, on);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
