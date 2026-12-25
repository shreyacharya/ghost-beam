#include "net.h"

#include <stdatomic.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#define CONNECTED_BIT BIT0
#define RETRY_US (30 * 1000000LL) /* a reconnect scan disturbs the link: retry rarely */

static const char *TAG = "gb";
static EventGroupHandle_t s_events;
static atomic_uint s_channel;
static esp_timer_handle_t s_retry;

static void retry(void *arg)
{
    (void)arg;
    esp_wifi_connect();
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *d = data;
        if (atomic_exchange(&s_channel, 0) != 0) {
            ESP_LOGW(TAG, "wifi: lost (reason %d)", d->reason);
        }
        xEventGroupClearBits(s_events, CONNECTED_BIT);
        esp_timer_stop(s_retry);
        esp_timer_start_once(s_retry, RETRY_US);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        wifi_ap_record_t ap;
        const uint8_t ch = esp_wifi_sta_get_ap_info(&ap) == ESP_OK ? ap.primary : 0;
        atomic_store(&s_channel, ch);
        ESP_LOGI(TAG, "wifi: connected ch=%u", ch);
        xEventGroupSetBits(s_events, CONNECTED_BIT);
    }
}

esp_err_t gb_net_connect(const char *ssid, const char *pass, const uint8_t *bssid_or_null, uint8_t *channel_out)
{
    s_events = xEventGroupCreate();
    const esp_timer_create_args_t targs = {.callback = retry, .name = "wifi-retry"};
    ESP_ERROR_CHECK(esp_timer_create(&targs, &s_retry));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));

    wifi_config_t cfg = {0};
    strncpy((char *)cfg.sta.ssid, ssid, sizeof cfg.sta.ssid);
    strncpy((char *)cfg.sta.password, pass, sizeof cfg.sta.password);
    cfg.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    cfg.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    if (bssid_or_null != NULL) {
        cfg.sta.bssid_set = true;
        memcpy(cfg.sta.bssid, bssid_or_null, sizeof cfg.sta.bssid);
        ESP_LOGI(TAG, "wifi: pinned to one access point");
    }
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &cfg));
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    ESP_ERROR_CHECK(esp_wifi_connect());

    const EventBits_t bits = xEventGroupWaitBits(s_events, CONNECTED_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(15000));
    if (!(bits & CONNECTED_BIT)) {
        ESP_LOGW(TAG, "wifi: not connected after 15 s, retrying in the background");
        return ESP_ERR_TIMEOUT;
    }
    *channel_out = (uint8_t)atomic_load(&s_channel);
    /* Reconnects start on this channel first, so a router that briefly drops us is found fast. */
    cfg.sta.channel = *channel_out;
    esp_wifi_set_config(WIFI_IF_STA, &cfg);
    return ESP_OK;
}

uint8_t gb_net_channel(void) { return (uint8_t)atomic_load(&s_channel); }
