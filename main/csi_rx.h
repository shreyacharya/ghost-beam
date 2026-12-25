#pragma once
/* CSI capture on node-b: one queued frame per packet received from src_mac. */
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

typedef struct {
    int64_t t_us;   /* esp_timer time at capture */
    int8_t rssi;    /* dBm */
    uint8_t len;    /* bytes used in buf */
    int8_t buf[128];
} gb_raw_csi_t;

/* Enables CSI (L-LTF only), filters frames by src_mac, queue depth 64. */
QueueHandle_t gb_csi_start(const uint8_t src_mac[6]);

/* Frames lost because the queue was full, since start. */
uint32_t gb_csi_drops(void);
