/* node-a: sends a beacon to node-b every 10 ms over ESP-NOW, on whatever channel node-b is on. */
#include <stdatomic.h>

#include "esp_log.h"
#include "esp_now.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gb/gb_chan.h"
#include "gb/gb_frame.h"
#include "gb_radio.h"
#include "nodes.h"
#include "sdkconfig.h"

static const char *TAG = "gb";
static atomic_uint s_fail;
static atomic_int s_result; /* last send: 0 none yet, 1 ACKed, 2 no ACK */

static void on_sent(const uint8_t *mac, esp_now_send_status_t status)
{
    (void)mac;
    if (status != ESP_NOW_SEND_SUCCESS) {
        atomic_fetch_add(&s_fail, 1);
    }
    atomic_store(&s_result, status == ESP_NOW_SEND_SUCCESS ? 1 : 2);
}

/* Feed the last send's result to the channel search; move the radio if it says so. */
static void follow_channel(gb_chan_t *chan)
{
    const int result = atomic_exchange(&s_result, 0);
    if (result == 0) return;
    const uint8_t was = chan->channel;
    const bool was_searching = chan->searching;
    bool found;
    const uint8_t ch = gb_chan_on_result(chan, result == 1, &found);
    if (chan->searching && !was_searching) ESP_LOGW(TAG, "chan: no ACKs on %u, searching", was);
    if (found) ESP_LOGI(TAG, "chan: %u", ch);
    if (ch != was) esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
}

/* Returns true if the beacon was handed to ESP-NOW. */
static bool send_beacon(const uint8_t *peer, gb_beacon_t *b)
{
    uint8_t frame[GB_BEACON_LEN];
    b->uptime_ms = (uint32_t)(esp_timer_get_time() / 1000);
    gb_beacon_encode(b, frame);
    const bool ok = esp_now_send(peer, frame, sizeof frame) == ESP_OK;
    if (!ok) {
        atomic_fetch_add(&s_fail, 1);
        atomic_store(&s_result, 2);
    }
    b->seq++;
    return ok;
}

static void start_link(const uint8_t *mac_a, const uint8_t *mac_b)
{
    ESP_ERROR_CHECK(gb_radio_start(mac_a, CONFIG_GB_CHANNEL));
    ESP_ERROR_CHECK(gb_radio_add_peer(mac_b));
    /* OFDM (HT20 MCS0) instead of the 1 Mbit/s DSSS default: CSI needs an L-LTF to measure. */
    esp_now_rate_config_t rate = {.phymode = WIFI_PHY_MODE_HT20, .rate = WIFI_PHY_RATE_MCS0_LGI};
    ESP_ERROR_CHECK(esp_now_set_peer_rate_config(mac_b, &rate));
    ESP_ERROR_CHECK(esp_now_register_send_cb(on_sent));
}

void node_a_run(void)
{
    static const uint8_t mac_a[6] = GB_MAC_A, mac_b[6] = GB_MAC_B;
    ESP_LOGI(TAG, "node-a up");
    led_init();
    start_link(mac_a, mac_b);
    gb_chan_t chan;
    gb_chan_init(&chan, CONFIG_GB_CHANNEL);
    gb_beacon_t b = {0};
    unsigned sent = 0;
    int64_t window_start = esp_timer_get_time();
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(10));
        follow_channel(&chan);
        sent += send_beacon(mac_b, &b) ? 1 : 0;
        if (b.seq % 100 == 0) led_toggle();
        const int64_t now = esp_timer_get_time();
        if (now - window_start >= 5000000) {
            ESP_LOGI(TAG, "tx: sent/s=%u fail=%u", sent / 5, atomic_exchange(&s_fail, 0));
            sent = 0;
            window_start = now;
        }
    }
}
