#pragma once
/* Wi-Fi radio for the ESP-NOW link: STA mode, never connected to an access point. */
#include <stdint.h>

#include "esp_err.h"

/* Fixed locally-administered MACs, so neither board needs the other's factory MAC. */
#define GB_MAC_A {0x02, 0x57, 0x54, 0x00, 0x00, 0x0A}
#define GB_MAC_B {0x02, 0x57, 0x54, 0x00, 0x00, 0x0B}

/* NVS, netif, Wi-Fi STA started (not connected), MAC set, channel set, ESP-NOW up. */
esp_err_t gb_radio_start(const uint8_t mac[6], uint8_t channel);

/* Unicast peer on the current channel, unencrypted. */
esp_err_t gb_radio_add_peer(const uint8_t mac[6]);
