#include "gb/gb_chan.h"

void gb_chan_init(gb_chan_t *c, uint8_t channel)
{
    c->channel = channel;
    c->fails = 0;
    c->searching = false;
}

uint8_t gb_chan_on_result(gb_chan_t *c, bool acked, bool *found)
{
    *found = false;
    if (acked) {
        *found = c->searching;
        c->searching = false;
        c->fails = 0;
        return c->channel;
    }
    if (c->searching) {
        c->channel = c->channel >= GB_CHAN_MAX ? 1 : (uint8_t)(c->channel + 1);
        return c->channel;
    }
    if (++c->fails >= GB_CHAN_FAILS_TO_SEARCH) {
        c->searching = true;
        c->channel = 1;
    }
    return c->channel;
}
