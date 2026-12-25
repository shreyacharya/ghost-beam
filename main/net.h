#pragma once
/* node-b's Wi-Fi station link to the router, for phone notifications. */
#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

/* Join the network (power save stays off) and wait up to 15 s. On success *channel_out is the
 * router's channel, which the ESP-NOW link then follows. Reconnects on its own afterwards and
 * logs `wifi: connected ch=<n>` / `wifi: lost`. A non-NULL bssid_or_null (6 bytes) restricts the
 * join to that one access point. The joined channel is saved (store.h, so call gb_store_init()
 * first) and later attempts, also after a reset, scan it alone until the network is not found there. */
esp_err_t gb_net_connect(const char *ssid, const char *pass, const uint8_t *bssid_or_null, uint8_t *channel_out);

/* The router's channel while connected, else 0. */
uint8_t gb_net_channel(void);

/* True from each join attempt (esp_wifi_connect) until it ends in GOT_IP or a disconnect:
 * the radio may be scanning other channels and beacons can stop for seconds. A join that has not
 * reached an IP yet is retried up to 5 times 2 s apart (logged `wifi: join failed (reason <n>),
 * retry <i>/5`); then retries back off 30 s, 60 s, 120 s, then every 300 s. An IP resets both. */
bool gb_net_scanning(void);
