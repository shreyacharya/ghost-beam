#include "gb/gb_press.h"

void gb_press_init(gb_press_fsm_t *f, uint32_t long_ms)
{
    *f = (gb_press_fsm_t){.long_ms = long_ms};
}

static gb_press_t on_release(gb_press_fsm_t *f)
{
    const bool was_long = f->long_sent;
    f->down = false;
    f->long_sent = false;
    return was_long ? GB_PRESS_NONE : GB_PRESS_SHORT;
}

gb_press_t gb_press_update(gb_press_fsm_t *f, bool down, uint64_t now_ms)
{
    if (!down) return f->down ? on_release(f) : GB_PRESS_NONE;
    if (!f->down) {
        f->down = true;
        f->down_ms = now_ms;
        return GB_PRESS_NONE;
    }
    if (f->long_sent || now_ms - f->down_ms < f->long_ms) return GB_PRESS_NONE;
    f->long_sent = true;
    return GB_PRESS_LONG;
}
