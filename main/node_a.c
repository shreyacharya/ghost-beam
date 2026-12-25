/* node-a: sends a beacon to node-b every 10 ms over ESP-NOW. */
#include <stdatomic.h>

#include "esp_log.h"
#include "esp_now.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gb/gb_frame.h"
#include "gb_radio.h"
#include "nodes.h"
#include "sdkconfig.h"

static const char *TAG = "gb";
static atomic_uint s_fail;

static void on_sent(const uint8_t *mac, esp_now_send_status_t status)
{
    (void)mac;
    if (status != ESP_NOW_SEND_SUCCESS) {
        atomic_fetch_add(&s_fail, 1);
    }
}

void node_a_run(void)
{
    static const uint8_t mac_a[6] = GB_MAC_A, mac_b[6] = GB_MAC_B;
    ESP_LOGI(TAG, "node-a up");
    led_init();
    ESP_ERROR_CHECK(gb_radio_start(mac_a, CONFIG_GB_CHANNEL));
    ESP_ERROR_CHECK(gb_radio_add_peer(mac_b));
    /* OFDM (HT20 MCS0) instead of the 1 Mbit/s DSSS default: CSI needs an L-LTF to measure. */
    esp_now_rate_config_t rate = {.phymode = WIFI_PHY_MODE_HT20, .rate = WIFI_PHY_RATE_MCS0_LGI};
    ESP_ERROR_CHECK(esp_now_set_peer_rate_config(mac_b, &rate));
    ESP_ERROR_CHECK(esp_now_register_send_cb(on_sent));

    gb_beacon_t b = {0};
    uint8_t frame[GB_BEACON_LEN];
    unsigned sent = 0;
    int64_t window_start = esp_timer_get_time();
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(10));
        b.uptime_ms = (uint32_t)(esp_timer_get_time() / 1000);
        gb_beacon_encode(&b, frame);
        if (esp_now_send(mac_b, frame, sizeof frame) == ESP_OK) {
            sent++;
        } else {
            atomic_fetch_add(&s_fail, 1);
        }
        b.seq++;
        if (b.seq % 100 == 0) {
            led_toggle();
        }
        const int64_t now = esp_timer_get_time();
        if (now - window_start >= 5000000) {
            ESP_LOGI(TAG, "tx: sent/s=%u fail=%u", sent / 5, atomic_exchange(&s_fail, 0));
            sent = 0;
            window_start = now;
        }
    }
}
