#include "test_hooks.h"

#include "sdkconfig.h"

#if CONFIG_GB_TEST_HOOKS
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "notify.h"

static const char *TAG = "gb";
static atomic_bool s_raw;
static _Atomic int64_t s_perturb_until_us;

static void cmd_perturb(const char *arg)
{
    const long ms = strtol(arg, NULL, 10);
    if (ms <= 0 || ms > 600000) {
        ESP_LOGW(TAG, "test: perturb needs 1-600000 ms");
        return;
    }
    atomic_store(&s_perturb_until_us, esp_timer_get_time() + (int64_t)ms * 1000);
    ESP_LOGI(TAG, "test: perturb %ld", ms);
}

static void set_raw(bool on)
{
    atomic_store(&s_raw, on);
    ESP_LOGI(TAG, "test: raw %s", on ? "on" : "off");
}

static void set_notify_fail(bool on)
{
    gb_notify_force_fail(on);
    ESP_LOGI(TAG, "test: notify-fail %s", on ? "on" : "off");
}

/* Drop the router link; net.c's retry timer joins again (first retry after 30 s). */
static void cmd_wifi_drop(const char *arg)
{
    (void)arg;
    ESP_LOGI(TAG, "test: wifi-drop");
    esp_wifi_disconnect();
}

static void cmd_raw_on(const char *arg) { (void)arg; set_raw(true); }
static void cmd_raw_off(const char *arg) { (void)arg; set_raw(false); }
static void cmd_notify_fail_on(const char *arg) { (void)arg; set_notify_fail(true); }
static void cmd_notify_fail_off(const char *arg) { (void)arg; set_notify_fail(false); }

/* A command with takes_arg matches as a prefix; the rest of the line is its argument. */
static const struct {
    const char *name;
    bool takes_arg;
    void (*run)(const char *arg);
} COMMANDS[] = {
    {"test perturb ", true, cmd_perturb},
    {"test raw on", false, cmd_raw_on},
    {"test raw off", false, cmd_raw_off},
    {"test notify-fail on", false, cmd_notify_fail_on},
    {"test notify-fail off", false, cmd_notify_fail_off},
    {"test wifi-drop", false, cmd_wifi_drop},
};

static void handle(const char *line)
{
    for (size_t i = 0; i < sizeof COMMANDS / sizeof COMMANDS[0]; i++) {
        const size_t n = strlen(COMMANDS[i].name);
        const bool match = COMMANDS[i].takes_arg ? strncmp(line, COMMANDS[i].name, n) == 0
                                                 : strcmp(line, COMMANDS[i].name) == 0;
        if (match) {
            COMMANDS[i].run(line + n);
            return;
        }
    }
    ESP_LOGW(TAG, "test: unknown command '%s'", line);
}

static void hooks_task(void *arg)
{
    (void)arg;
    char line[48];
    size_t len = 0;
    ESP_LOGI(TAG, "test: hooks on");
    for (;;) {
        uint8_t c;
        if (uart_read_bytes(CONFIG_ESP_CONSOLE_UART_NUM, &c, 1, portMAX_DELAY) != 1) continue;
        if (c == '\r' || c == '\n') {
            if (len > 0) {
                line[len] = '\0';
                handle(line);
                len = 0;
            }
        } else if (len < sizeof line - 1) {
            line[len++] = (char)c;
        } else {
            len = 0; /* overlong: drop it */
        }
    }
}

void gb_hooks_start(void)
{
    /* RX only; output keeps going through the console as before. */
    ESP_ERROR_CHECK(uart_driver_install(CONFIG_ESP_CONSOLE_UART_NUM, 256, 0, 0, NULL, 0));
    xTaskCreate(hooks_task, "hooks", 3072, NULL, 2, NULL);
}

bool gb_hooks_raw(void) { return atomic_load(&s_raw); }

void gb_hooks_apply(int64_t now_us, float *amps, size_t n)
{
    if (now_us >= atomic_load(&s_perturb_until_us)) return;
    /* A bump on the lower half of the band: changes the shape, which normalising keeps
     * (a uniform gain would be normalised away). */
    for (size_t i = 0; i < n / 2; i++) amps[i] *= 2.0f;
}

#else

void gb_hooks_start(void) {}
bool gb_hooks_raw(void) { return false; }
void gb_hooks_apply(int64_t now_us, float *amps, size_t n)
{
    (void)now_us;
    (void)amps;
    (void)n;
}

#endif
