#include "notify.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define ATTEMPTS 3
#define UNREACHABLE_URL "http://192.0.2.1:9/gb" /* TEST-NET-1: never answers */

static const char *TAG = "gb";
static QueueHandle_t s_q;
static char s_url[192];
static atomic_bool s_force_fail;

static esp_err_t post(const char *url, const gb_notice_t *n, int *status)
{
    esp_http_client_config_t cfg = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 4000,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (c == NULL) return ESP_ERR_NO_MEM;
    char prio[4];
    snprintf(prio, sizeof prio, "%u", n->priority);
    esp_http_client_set_header(c, "Title", n->title);
    esp_http_client_set_header(c, "Priority", prio);
    esp_http_client_set_post_field(c, n->message, (int)strlen(n->message));
    esp_err_t err = esp_http_client_perform(c);
    *status = esp_http_client_get_status_code(c);
    esp_http_client_cleanup(c);
    if (err == ESP_OK && (*status < 200 || *status >= 300)) err = ESP_FAIL;
    return err;
}

static void notify_task(void *arg)
{
    (void)arg;
    gb_notice_t n;
    for (;;) {
        xQueueReceive(s_q, &n, portMAX_DELAY);
        esp_err_t err = ESP_FAIL;
        int status = 0;
        for (int i = 0; i < ATTEMPTS; i++) {
            if (i > 0) vTaskDelay(pdMS_TO_TICKS(2000));
            err = post(atomic_load(&s_force_fail) ? UNREACHABLE_URL : s_url, &n, &status);
            if (err == ESP_OK) break;
        }
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "notify: sent %s", n.title);
        } else {
            ESP_LOGW(TAG, "notify: failed %s %s (http %d)", n.title, esp_err_to_name(err), status);
        }
    }
}

void gb_notify_start(const char *server, const char *topic)
{
    if (!gb_ntfy_url(s_url, sizeof s_url, server, topic)) {
        ESP_LOGI(TAG, "notify: off (no server or topic): LED only");
        return;
    }
    s_q = xQueueCreate(8, sizeof(gb_notice_t));
    xTaskCreate(notify_task, "notify", 8192, NULL, 2, NULL);
}

bool gb_notify_send(const gb_notice_t *n)
{
    if (s_q == NULL) {
        ESP_LOGI(TAG, "notify: (disabled) %s", n->title);
        return false;
    }
    if (xQueueSend(s_q, n, 0) != pdTRUE) {
        ESP_LOGW(TAG, "notify: queue full, dropped %s", n->title);
        return false;
    }
    return true;
}

void gb_notify_force_fail(bool on) { atomic_store(&s_force_fail, on); }
