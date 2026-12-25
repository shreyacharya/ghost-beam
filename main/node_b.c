/* node-b: receives node-a's beacons and prints one raw CSI line per frame. */
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "csi_rx.h"
#include "esp_log.h"
#include "esp_now.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "gb/gb_csi.h"
#include "gb/gb_frame.h"
#include "gb_radio.h"
#include "nodes.h"
#include "sdkconfig.h"

static const char *TAG = "gb";
static const uint8_t s_mac_a[6] = GB_MAC_A;
static _Atomic uint32_t s_seq;
static atomic_uint s_gaps;
static atomic_bool s_have_seq;

/* Wi-Fi task: decode the beacon, count missing sequence numbers. */
static void on_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    gb_beacon_t b;
    if (memcmp(info->src_addr, s_mac_a, 6) != 0 || len < 0 || !gb_beacon_decode(data, (size_t)len, &b)) {
        return;
    }
    if (atomic_load(&s_have_seq)) {
        const uint32_t last = atomic_load(&s_seq);
        if (b.seq > last) { /* lower = node-a restarted: not a gap */
            atomic_fetch_add(&s_gaps, b.seq - last - 1);
        }
    }
    atomic_store(&s_seq, b.seq);
    atomic_store(&s_have_seq, true);
}

void node_b_run(void)
{
    static const uint8_t mac_b[6] = GB_MAC_B;
    ESP_LOGI(TAG, "node-b up");
    led_init();
    ESP_ERROR_CHECK(gb_radio_start(mac_b, CONFIG_GB_CHANNEL));
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    ESP_ERROR_CHECK(esp_now_register_recv_cb(on_recv));
    QueueHandle_t q = gb_csi_start(s_mac_a);

    static gb_raw_csi_t f;
    static float amp[GB_MAX_SC];
    static char line[16 + 64 * 7 + 48];
    unsigned frames = 0;
    uint32_t drops_seen = 0;
    int64_t window_start = esp_timer_get_time();
    for (;;) {
        if (xQueueReceive(q, &f, pdMS_TO_TICKS(100)) == pdTRUE) {
            const size_t n = gb_csi_amplitudes(f.buf, f.len, amp, GB_MAX_SC);
            int pos = snprintf(line, sizeof line, "CSV,raw,%lld,%lu,%d", (long long)(f.t_us / 1000),
                               (unsigned long)atomic_load(&s_seq), f.rssi);
            for (size_t k = 0; k < n && pos < (int)sizeof line - 8; k++) {
                pos += snprintf(line + pos, sizeof line - (size_t)pos, ",%.1f", (double)amp[k]);
            }
            line[pos++] = '\n';
            fwrite(line, 1, (size_t)pos, stdout);
            frames++;
            if (frames % 100 == 0) {
                led_toggle();
            }
        }
        const int64_t now = esp_timer_get_time();
        if (now - window_start >= 5000000) {
            const uint32_t drops = gb_csi_drops();
            ESP_LOGI(TAG, "link: frames/s=%u gaps=%u drops=%lu", frames / 5, atomic_exchange(&s_gaps, 0),
                     (unsigned long)(drops - drops_seen));
            drops_seen = drops;
            frames = 0;
            window_start = now;
        }
    }
}
