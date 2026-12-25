#include "net.h"

#include <stdatomic.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "gb/gb_join.h"
#include "store.h"

#define CONNECTED_BIT BIT0

static const char *TAG = "gb";
static EventGroupHandle_t s_events;
static atomic_uint s_channel;
static atomic_bool s_scanning;
static esp_timer_handle_t s_retry;
static gb_join_t s_join;     /* event task only */
static bool s_joined;        /* event task only: GOT_IP since the last disconnect */
static wifi_config_t s_cfg;  /* filled before the first attempt; then only start_connect() writes it */
static atomic_bool s_on_hint;      /* the attempt in flight scans only the saved channel */
static atomic_bool s_hint_dropped; /* the saved channel was wrong: scan all for this boot */

/* Point the next attempt at the saved channel alone, or at all channels. */
static void aim_scan(void)
{
    static bool logged;
    const uint8_t ch = gb_join_scan_channel(gb_store_wifi_ch(), atomic_load(&s_hint_dropped));
    s_cfg.sta.channel = ch;
    s_cfg.sta.scan_method = ch != 0 ? WIFI_FAST_SCAN : WIFI_ALL_CHANNEL_SCAN;
    atomic_store(&s_on_hint, ch != 0);
    if (ch != 0 && !logged) {
        ESP_LOGI(TAG, "wifi: trying saved channel %d", ch);
        logged = true;
    }
    const esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &s_cfg);
    if (err != ESP_OK) ESP_LOGW(TAG, "wifi: set config failed: %s", esp_err_to_name(err));
}

/* Every join attempt goes through here so gb_net_scanning() knows the radio may be away. */
static esp_err_t start_connect(void)
{
    atomic_store(&s_scanning, true);
    aim_scan();
    const esp_err_t err = esp_wifi_connect();
    if (err != ESP_OK) atomic_store(&s_scanning, false);
    return err;
}

static void retry(void *arg)
{
    (void)arg;
    (void)start_connect();
}

/* A refused first join (the access point still holds us from before a reset) is retried in 2 s;
 * a reconnect scan takes the radio off the beacon channel, so later retries back off. */
static void schedule_retry(int reason)
{
    unsigned fast_try;
    const uint32_t ms = gb_join_on_fail(&s_join, s_joined, &fast_try);
    s_joined = false;
    if (fast_try != 0) ESP_LOGW(TAG, "wifi: join failed (reason %d), retry %u/%u", reason, fast_try, GB_JOIN_FAST_TRIES);
    esp_timer_stop(s_retry);
    esp_timer_start_once(s_retry, ms * 1000LL);
}

/* A disconnect that ends an attempt on the saved channel may show that the channel is stale. */
static void check_hint(int reason)
{
    if (!atomic_exchange(&s_on_hint, false) || !gb_join_drop_hint(reason)) return;
    atomic_store(&s_hint_dropped, true);
    ESP_LOGW(TAG, "wifi: saved channel not found, scanning all");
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
        atomic_store(&s_scanning, false);
        check_hint(d->reason);
        schedule_retry(d->reason);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        wifi_ap_record_t ap;
        const uint8_t ch = esp_wifi_sta_get_ap_info(&ap) == ESP_OK ? ap.primary : 0;
        atomic_store(&s_channel, ch);
        atomic_store(&s_scanning, false);
        atomic_store(&s_on_hint, false); /* this attempt succeeded */
        if (ch != 0) gb_store_set_wifi_ch(ch);
        gb_join_on_ip(&s_join);
        s_joined = true;
        ESP_LOGI(TAG, "wifi: connected ch=%u", ch);
        xEventGroupSetBits(s_events, CONNECTED_BIT);
    }
}

esp_err_t gb_net_connect(const char *ssid, const char *pass, const uint8_t *bssid_or_null, uint8_t *channel_out)
{
    s_events = xEventGroupCreate();
    gb_join_init(&s_join);
    const esp_timer_create_args_t targs = {.callback = retry, .name = "wifi-retry"};
    ESP_ERROR_CHECK(esp_timer_create(&targs, &s_retry));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));

    strncpy((char *)s_cfg.sta.ssid, ssid, sizeof s_cfg.sta.ssid);
    strncpy((char *)s_cfg.sta.password, pass, sizeof s_cfg.sta.password);
    s_cfg.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    if (bssid_or_null != NULL) {
        s_cfg.sta.bssid_set = true;
        memcpy(s_cfg.sta.bssid, bssid_or_null, sizeof s_cfg.sta.bssid);
        ESP_LOGI(TAG, "wifi: pinned to one access point");
    }
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    ESP_ERROR_CHECK(start_connect());

    const EventBits_t bits = xEventGroupWaitBits(s_events, CONNECTED_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(15000));
    if (!(bits & CONNECTED_BIT)) {
        ESP_LOGW(TAG, "wifi: not connected after 15 s, retrying in the background");
        return ESP_ERR_TIMEOUT;
    }
    *channel_out = (uint8_t)atomic_load(&s_channel);
    return ESP_OK;
}

uint8_t gb_net_channel(void) { return (uint8_t)atomic_load(&s_channel); }

bool gb_net_scanning(void) { return atomic_load(&s_scanning); }
