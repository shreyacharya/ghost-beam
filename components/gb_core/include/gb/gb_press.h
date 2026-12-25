#pragma once
/* Button gestures from the debounced button level: a short press fires on release, a long press
 * fires once while still held (so the LED can react at once); its release fires nothing. */
#include <stdbool.h>
#include <stdint.h>

typedef enum { GB_PRESS_NONE, GB_PRESS_SHORT, GB_PRESS_LONG } gb_press_t;

typedef struct {
    bool down;
    bool long_sent;
    uint64_t down_ms;
    uint32_t long_ms;
} gb_press_fsm_t;

void gb_press_init(gb_press_fsm_t *f, uint32_t long_ms);
/* Call every loop with the debounced level (true = held down). */
gb_press_t gb_press_update(gb_press_fsm_t *f, bool down, uint64_t now_ms);
