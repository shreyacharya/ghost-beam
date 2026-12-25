#include "esp_log.h"
#include "nodes.h"

static const char *TAG = "gb";

void node_b_run(void)
{
    ESP_LOGI(TAG, "node-b up");
    blink_forever();
}
