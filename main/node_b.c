/* node-b: receives node-a's beacons, runs the detector on the CSI and shows it on the LED. */
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "csi_rx.h"
#include "esp_log.h"
#include "esp_now.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "button.h"
#include "config.h"
#include "gb/gb_arming.h"
#include "gb/gb_csi.h"
#include "gb/gb_csvline.h"
#include "gb/gb_detector.h"
#include "gb/gb_policy.h"
#include "gb/gb_frame.h"
#include "gb_radio.h"
#include "net.h"
#include "nodes.h"
#include "notify.h"
#include "store.h"
#include "test_hooks.h"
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

/* LED base pattern: the higher-priority of the detector state and the arming state. */
static gb_led_pattern_t led_for(gb_state_t st, gb_arm_state_t arm)
{
    gb_led_pattern_t det = GB_LED_IDLE, a = GB_LED_IDLE;
    switch (st) {
    case GB_ST_CALIBRATING: det = GB_LED_CALIBRATING; break;
    case GB_ST_OBSTRUCTED: det = GB_LED_OBSTRUCTED; break;
    case GB_ST_LINK_DOWN: det = GB_LED_LINK_LOST; break;
    default: break;
    }
    if (arm == GB_ARM_EXIT_DELAY) a = GB_LED_EXIT_DELAY;
    if (arm == GB_ARM_ARMED) a = GB_LED_ARMED;
    return det > a ? det : a;
}

static void print_raw(const gb_raw_csi_t *f, uint32_t seq, const float *amp, size_t n)
{
    static char line[16 + 64 * 7 + 48];
    int pos = snprintf(line, sizeof line, "CSV,raw,%lld,%lu,%d", (long long)(f->t_us / 1000),
                       (unsigned long)seq, f->rssi);
    for (size_t k = 0; k < n && pos < (int)sizeof line - 8; k++) {
        pos += snprintf(line + pos, sizeof line - (size_t)pos, ",%.1f", (double)amp[k]);
    }
    line[pos++] = '\n';
    fwrite(line, 1, (size_t)pos, stdout);
}

void node_b_run(void)
{
    static const uint8_t mac_b[6] = GB_MAC_B;
    ESP_LOGI(TAG, "node-b up");
    gb_led_start(CONFIG_GB_LED_GPIO);
    gb_led_set_base(GB_LED_CALIBRATING);
    ESP_ERROR_CHECK(gb_radio_start(mac_b, CONFIG_GB_CHANNEL));
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    ESP_ERROR_CHECK(esp_now_register_recv_cb(on_recv));
    QueueHandle_t q = gb_csi_start(s_mac_a);
    gb_store_init();
    static gb_arm_t arm;
    gb_arm_init(&arm, gb_store_armed());
    ESP_LOGI(TAG, "boot: armed=%d", gb_arm_is_armed(&arm) ? 1 : 0);
    gb_button_init(CONFIG_GB_BUTTON_GPIO);
    gb_hooks_start();

    static gb_cfg_t cfg;
    gb_cfg_load(&cfg);
    uint8_t channel = CONFIG_GB_CHANNEL;
    if (cfg.ssid[0] != '\0' && cfg.topic[0] != '\0') {
        (void)gb_net_connect(cfg.ssid, cfg.pass, &channel); /* keeps retrying if it times out */
        gb_notify_start(cfg.server, cfg.topic);
    } else {
        ESP_LOGI(TAG, "wifi: off, LED only (no SSID or topic), ch=%d", CONFIG_GB_CHANNEL);
    }
    memset(&cfg, 0, sizeof cfg); /* the password is not needed any more */

    static gb_det_t det;
    static gb_raw_csi_t f;
    static float amp[GB_MAX_SC];
    static gb_meas_t m;
    static char line[96];
    const gb_params_t params = gb_params_default();
    gb_det_init(&det, &params);
    static gb_policy_t policy;
    static gb_notice_t notice;
    gb_policy_init(&policy);
    gb_policy_started(gb_arm_is_armed(&arm), &notice);
    gb_notify_send(&notice);
    uint8_t last_channel = gb_net_channel();
    ESP_LOGI(TAG, "node-b ready");
    unsigned frames = 0;
    uint32_t drops_seen = 0;
    int64_t window_start = esp_timer_get_time();
    for (;;) {
        gb_event_t ev = GB_EV_NONE;
        if (xQueueReceive(q, &f, pdMS_TO_TICKS(20)) == pdTRUE) {
            const uint32_t seq = atomic_load(&s_seq);
            const size_t n = gb_csi_amplitudes(f.buf, f.len, amp, GB_MAX_SC);
            if (gb_hooks_raw()) {
                print_raw(&f, seq, amp, n);
            }
            m.t_ms = (uint64_t)(f.t_us / 1000);
            m.seq = seq;
            m.rssi = f.rssi;
            m.n = gb_csi_select(amp, n, m.amps);
            gb_hooks_apply(f.t_us, m.amps, m.n);
            ev = gb_det_on_frame(&det, &m);
            const int len = gb_csv_line(line, sizeof line - 1, &m, &det, gb_arm_is_armed(&arm));
            line[len] = '\n';
            fwrite(line, 1, (size_t)len + 1, stdout);
            frames++;
        }
        const int64_t now = esp_timer_get_time();
        const gb_event_t tick_ev = gb_det_tick(&det, (uint64_t)(now / 1000));
        if (tick_ev != GB_EV_NONE) ev = tick_ev;
        const uint64_t now_ms = (uint64_t)(now / 1000);
        if (ev != GB_EV_NONE) {
            ESP_LOGI(TAG, "event: %s", gb_event_name(ev));
            if (ev == GB_EV_CROSSING) gb_led_flash_crossing();
            if (gb_policy_on_event(&policy, ev, now_ms, gb_arm_is_armed(&arm), &notice)) gb_notify_send(&notice);
        }
        if (gb_policy_tick(&policy, now_ms, &notice)) gb_notify_send(&notice);
        const uint8_t ch = gb_net_channel();
        if (ch != 0 && ch != last_channel) { /* the router moved us: the old baseline is void */
            ESP_LOGI(TAG, "chan: %u, recalibrating", ch);
            gb_det_recalibrate(&det);
            last_channel = ch;
        }
        gb_arm_event_t aev = GB_ARM_EV_NONE;
        if (gb_button_pressed(now_ms)) {
            aev = gb_arm_toggle(&arm, now_ms);
            gb_store_set_armed(gb_arm_persisted(&arm));
        } else {
            aev = gb_arm_tick(&arm, now_ms);
        }
        if (aev != GB_ARM_EV_NONE) {
            ESP_LOGI(TAG, "arm: %s", gb_arm_event_name(aev));
            if (gb_policy_on_arm(&policy, aev, &notice)) gb_notify_send(&notice);
        }
        gb_led_set_base(led_for(gb_det_state(&det), gb_arm_state(&arm)));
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
