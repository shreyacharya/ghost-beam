#include "config.h"

#include <stdio.h>

#include "esp_log.h"
#include "gb/gb_mac.h"
#include "nvs.h"
#include "sdkconfig.h"

static const char *TAG = "gb";

/* Copy key from NVS into dst, or the fallback; returns 1 if it came from NVS. */
static int get(nvs_handle_t h, const char *key, char *dst, size_t cap, const char *fallback)
{
    size_t len = cap;
    if (h != 0 && nvs_get_str(h, key, dst, &len) == ESP_OK) return 1;
    snprintf(dst, cap, "%s", fallback);
    return 0;
}

/* Optional and NVS only: no key means node-b chooses the access point itself. */
static void get_bssid(nvs_handle_t h, gb_cfg_t *c)
{
    char s[18];
    size_t len = sizeof s;
    c->bssid_set = false;
    if (h == 0) return;
    const esp_err_t err = nvs_get_str(h, "bssid", s, &len);
    if (err == ESP_ERR_NVS_NOT_FOUND) return;
    c->bssid_set = err == ESP_OK && gb_parse_mac(s, c->bssid);
    if (!c->bssid_set) ESP_LOGW(TAG, "cfg: bssid ignored (bad format)");
}

void gb_cfg_load(gb_cfg_t *c)
{
    nvs_handle_t h = 0;
    if (nvs_open("gbcfg", NVS_READONLY, &h) != ESP_OK) h = 0;
    int from_nvs = get(h, "ssid", c->ssid, sizeof c->ssid, CONFIG_GB_WIFI_SSID);
    from_nvs += get(h, "pass", c->pass, sizeof c->pass, CONFIG_GB_WIFI_PASS);
    from_nvs += get(h, "server", c->server, sizeof c->server, CONFIG_GB_NTFY_SERVER);
    from_nvs += get(h, "topic", c->topic, sizeof c->topic, CONFIG_GB_NTFY_TOPIC);
    get_bssid(h, c);
    if (h != 0) nvs_close(h);
    ESP_LOGI(TAG, "cfg: %d of 4 settings from nvs, the rest from the build", from_nvs);
}
