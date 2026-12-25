#pragma once
/* BOOT button: active low with the internal pull-up (GPIO0). Short press arms/disarms; holding it
 * 3 s re-learns the doorway (gestures are worked out by gb_press in gb_core). */
#include <stdbool.h>
#include <stdint.h>

void gb_button_init(int gpio);
/* Poll often (every loop). Debounced level, true while held: 50 ms debounce, always false for the
 * first 1 s after boot. */
bool gb_button_down(uint64_t now_ms);
