#pragma once
/* Wi-Fi and ntfy settings for node-b: NVS namespace "gbcfg" first (the test rig writes it at
 * flash time), otherwise Kconfig (sdkconfig.defaults.local). Never logged. */

typedef struct {
    char ssid[33];
    char pass[65];
    char server[96];
    char topic[65];
} gb_cfg_t;

/* Call after NVS is initialised. */
void gb_cfg_load(gb_cfg_t *c);
