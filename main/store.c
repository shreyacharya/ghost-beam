#include "store.h"

#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "gb";
static nvs_handle_t s_nvs;
static bool s_ok;

void gb_store_init(void)
{
    const esp_err_t err = nvs_open("ghostbeam", NVS_READWRITE, &s_nvs);
    s_ok = err == ESP_OK;
    if (!s_ok) ESP_LOGE(TAG, "store: nvs_open failed: %s", esp_err_to_name(err));
}

static uint8_t get_u8(const char *key)
{
    uint8_t v = 0;
    return s_ok && nvs_get_u8(s_nvs, key, &v) == ESP_OK ? v : 0;
}

static void set_u8(const char *key, uint8_t v)
{
    if (!s_ok) return;
    esp_err_t err = nvs_set_u8(s_nvs, key, v);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err != ESP_OK) ESP_LOGE(TAG, "store: saving %s failed: %s", key, esp_err_to_name(err));
}

bool gb_store_armed(void) { return get_u8("armed") != 0; }

void gb_store_set_armed(bool v) { set_u8("armed", v ? 1 : 0); }

uint8_t gb_store_wifi_ch(void) { return get_u8("wifi_ch"); }

void gb_store_set_wifi_ch(uint8_t ch)
{
    if (ch != get_u8("wifi_ch")) set_u8("wifi_ch", ch);
}
