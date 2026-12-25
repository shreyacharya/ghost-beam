#include "csi_rx.h"

#include <stdatomic.h>
#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"

static const char *TAG = "csi_rx";
static QueueHandle_t s_queue;
static uint8_t s_src[6];
static atomic_uint s_drops;

/* Runs in the Wi-Fi task: copy and hand off, nothing slow here. */
static void on_csi(void *ctx, wifi_csi_info_t *info)
{
    (void)ctx;
    if (info == NULL || info->buf == NULL || memcmp(info->mac, s_src, 6) != 0) {
        return;
    }
    gb_raw_csi_t f;
    f.t_us = esp_timer_get_time();
    f.rssi = (int8_t)info->rx_ctrl.rssi;
    f.len = info->len > (int)sizeof f.buf ? (uint8_t)sizeof f.buf : (uint8_t)info->len;
    memcpy(f.buf, info->buf, f.len);
    if (xQueueSend(s_queue, &f, 0) != pdTRUE) {
        atomic_fetch_add(&s_drops, 1);
    }
}

QueueHandle_t gb_csi_start(const uint8_t src_mac[6])
{
    memcpy(s_src, src_mac, 6);
    s_queue = xQueueCreate(64, sizeof(gb_raw_csi_t));
    const wifi_csi_config_t cfg = {
        .lltf_en = true,
        .htltf_en = false,
        .stbc_htltf2_en = false,
        .ltf_merge_en = true,
        .channel_filter_en = false,
        .manu_scale = false,
        .shift = 0,
    };
    ESP_ERROR_CHECK(esp_wifi_set_csi_config(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_csi_rx_cb(on_csi, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_csi(true));
    ESP_LOGI(TAG, "CSI on");
    return s_queue;
}

uint32_t gb_csi_drops(void)
{
    return atomic_load(&s_drops);
}
