#pragma once
/* Settings kept across resets (NVS namespace "ghostbeam"). Call after NVS is initialised. */
#include <stdbool.h>
#include <stdint.h>

void gb_store_init(void);
bool gb_store_armed(void);
void gb_store_set_armed(bool v);
/* The Wi-Fi channel joined last, 0 if none is stored. Setting the stored value writes nothing. */
uint8_t gb_store_wifi_ch(void);
void gb_store_set_wifi_ch(uint8_t ch);
