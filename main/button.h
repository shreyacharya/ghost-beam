#pragma once
/* Arm/disarm button: active low with the internal pull-up (the BOOT button on GPIO0). */
#include <stdbool.h>
#include <stdint.h>

void gb_button_init(int gpio);
/* Poll often (every loop). True once per press: 50 ms debounce, ignored for 1 s after boot. */
bool gb_button_pressed(uint64_t now_ms);
