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
#include "gb/gb_press.h"
#include "gb/gb_frame.h"
#include "gb_radio.h"
#include "net.h"
#include "nodes.h"
#include "notify.h"
#include "store.h"
#include "test_hooks.h"
#include "sdkconfig.h"

static const char *TAG = "gb";
#define RELEARN_HOLD_MS 3000 /* hold BOOT this long to re-learn the empty doorway */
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

/* Everything the main loop works on. One instance, owned by node_b_run. */
typedef struct {
    QueueHandle_t csi;
    gb_det_t det;
    gb_arm_t arm;
    gb_policy_t policy;
    gb_notice_t notice;
    gb_press_fsm_t press;   /* BOOT button: short = arm/disarm, 3 s hold = re-learn */
    uint8_t channel;        /* last router channel seen */
    bool was_scanning;      /* gb_net_scanning() on the previous pass */
    unsigned frames;        /* in the current 5 s link window */
    uint32_t drops_seen;
    int64_t window_start_us;
} node_b_t;

static void notify_if(bool due, const gb_notice_t *n)
{
    if (due) gb_notify_send(n);
}

/* Radio, CSI, arming state, button and test hooks. */
static void start_board(node_b_t *b)
{
    static const uint8_t mac_b[6] = GB_MAC_B;
    gb_led_start(CONFIG_GB_LED_GPIO);
    gb_led_set_base(GB_LED_CALIBRATING);
    ESP_ERROR_CHECK(gb_radio_start(mac_b, CONFIG_GB_CHANNEL));
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    ESP_ERROR_CHECK(esp_now_register_recv_cb(on_recv));
    b->csi = gb_csi_start(s_mac_a);
    gb_store_init();
    gb_arm_init(&b->arm, gb_store_armed());
    ESP_LOGI(TAG, "boot: armed=%d", gb_arm_is_armed(&b->arm) ? 1 : 0);
    gb_button_init(CONFIG_GB_BUTTON_GPIO);
    gb_press_init(&b->press, RELEARN_HOLD_MS);
    gb_hooks_start();
}

/* Wi-Fi and ntfy when configured; otherwise LED only on the fixed channel. */
static void start_alerts(void)
{
    static gb_cfg_t cfg;
    gb_cfg_load(&cfg);
    uint8_t channel = CONFIG_GB_CHANNEL;
    if (cfg.ssid[0] != '\0' && cfg.topic[0] != '\0') {
        const uint8_t *bssid = cfg.bssid_set ? cfg.bssid : NULL;
        (void)gb_net_connect(cfg.ssid, cfg.pass, bssid, &channel); /* keeps retrying if it times out */
        gb_notify_start(cfg.server, cfg.topic);
    } else {
        ESP_LOGI(TAG, "wifi: off, LED only (no SSID or topic), ch=%d", CONFIG_GB_CHANNEL);
    }
    memset(&cfg, 0, sizeof cfg); /* the password is not needed any more */
}

/* One CSI frame: optional raw line, detector, CSV,det line. */
static gb_event_t handle_frame(node_b_t *b, const gb_raw_csi_t *f)
{
    static float amp[GB_MAX_SC];
    static gb_meas_t m;
    static char line[96];
    const uint32_t seq = atomic_load(&s_seq);
    const size_t n = gb_csi_amplitudes(f->buf, f->len, amp, GB_MAX_SC);
    if (gb_hooks_raw()) print_raw(f, seq, amp, n);
    m.t_ms = (uint64_t)(f->t_us / 1000);
    m.seq = seq;
    m.rssi = f->rssi;
    m.n = gb_csi_select(amp, n, m.amps);
    gb_hooks_apply(f->t_us, m.amps, m.n);
    const gb_event_t ev = gb_det_on_frame(&b->det, &m);
    const int len = gb_csv_line(line, sizeof line - 1, &m, &b->det, gb_arm_is_armed(&b->arm));
    line[len] = '\n';
    fwrite(line, 1, (size_t)len + 1, stdout);
    b->frames++;
    return ev;
}

static void handle_event(node_b_t *b, gb_event_t ev, uint64_t now_ms)
{
    if (ev != GB_EV_NONE) {
        ESP_LOGI(TAG, "event: %s", gb_event_name(ev));
        if (ev == GB_EV_CROSSING) gb_led_flash_crossing();
        notify_if(gb_policy_on_event(&b->policy, ev, now_ms, gb_arm_is_armed(&b->arm), &b->notice), &b->notice);
    }
    notify_if(gb_policy_tick(&b->policy, now_ms, &b->notice), &b->notice);
}

/* The router moved us to another channel: the old baseline is void. */
static void follow_channel(node_b_t *b)
{
    const uint8_t ch = gb_net_channel();
    if (ch == 0 || ch == b->channel) return;
    ESP_LOGI(TAG, "chan: %u, recalibrating", ch);
    gb_det_recalibrate(&b->det);
    b->channel = ch;
}

static void handle_arming(node_b_t *b, uint64_t now_ms)
{
    gb_arm_event_t aev;
    const gb_press_t p = gb_press_update(&b->press, gb_button_down(now_ms), now_ms);
    if (p == GB_PRESS_LONG) {
        ESP_LOGI(TAG, "button: re-learn");
        gb_det_recalibrate(&b->det);
    }
    if (p == GB_PRESS_SHORT) {
        aev = gb_arm_toggle(&b->arm, now_ms);
        gb_store_set_armed(gb_arm_persisted(&b->arm));
    } else {
        aev = gb_arm_tick(&b->arm, now_ms);
    }
    if (aev == GB_ARM_EV_NONE) return;
    ESP_LOGI(TAG, "arm: %s", gb_arm_event_name(aev));
    notify_if(gb_policy_on_arm(&b->policy, aev, &b->notice), &b->notice);
}

/* Our own Wi-Fi join scans take the radio off the beacon channel for seconds: that is not node-a
 * going away, so the link clock is held while scanning and once more when the scan ends. */
static void hold_while_scanning(node_b_t *b, uint64_t now_ms)
{
    const bool scanning = gb_net_scanning();
    if (scanning || b->was_scanning) gb_det_hold_link(&b->det, now_ms);
    b->was_scanning = scanning;
}

/* Every 5 s: frames/s, beacon gaps and CSI queue drops. */
static void report_link(node_b_t *b, int64_t now_us)
{
    if (now_us - b->window_start_us < 5000000) return;
    const uint32_t drops = gb_csi_drops();
    ESP_LOGI(TAG, "link: frames/s=%u gaps=%u drops=%lu", b->frames / 5, atomic_exchange(&s_gaps, 0),
             (unsigned long)(drops - b->drops_seen));
    b->drops_seen = drops;
    b->frames = 0;
    b->window_start_us = now_us;
}

void node_b_run(void)
{
    static node_b_t b;
    static gb_raw_csi_t f;
    ESP_LOGI(TAG, "node-b up");
    start_board(&b);
    start_alerts();
    xQueueReset(b.csi); /* frames from before the Wi-Fi join are seconds old: never score them */
    const gb_params_t params = gb_params_default();
    gb_det_init(&b.det, &params);
    gb_policy_init(&b.policy);
    gb_policy_started(gb_arm_is_armed(&b.arm), &b.notice);
    gb_notify_send(&b.notice);
    b.channel = gb_net_channel();
    b.window_start_us = esp_timer_get_time();
    ESP_LOGI(TAG, "node-b ready");
    for (;;) {
        gb_event_t ev = GB_EV_NONE;
        if (xQueueReceive(b.csi, &f, pdMS_TO_TICKS(20)) == pdTRUE) ev = handle_frame(&b, &f);
        const int64_t now_us = esp_timer_get_time();
        const uint64_t now_ms = (uint64_t)(now_us / 1000);
        hold_while_scanning(&b, now_ms);
        handle_event(&b, ev, now_ms); /* both events count: a tick event never hides a frame's */
        handle_event(&b, gb_det_tick(&b.det, now_ms), now_ms);
        follow_channel(&b);
        handle_arming(&b, now_ms);
        gb_led_set_base(led_for(gb_det_state(&b.det), gb_arm_state(&b.arm)));
        report_link(&b, now_us);
    }
}
