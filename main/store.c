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

bool gb_store_armed(void)
{
    uint8_t v = 0;
    return s_ok && nvs_get_u8(s_nvs, "armed", &v) == ESP_OK && v != 0;
}

void gb_store_set_armed(bool v)
{
    if (!s_ok) return;
    esp_err_t err = nvs_set_u8(s_nvs, "armed", v ? 1 : 0);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err != ESP_OK) ESP_LOGE(TAG, "store: saving armed failed: %s", esp_err_to_name(err));
}
