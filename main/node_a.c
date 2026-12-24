#include "esp_log.h"
#include "nodes.h"

static const char *TAG = "gb";

void node_a_run(void)
{
    ESP_LOGI(TAG, "node-a up");
    blink_forever();
}
