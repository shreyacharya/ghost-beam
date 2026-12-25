#include "gb/gb_join.h"

static const uint32_t BACK_OFF_MS[] = {30000, 60000, 120000, 300000};
#define BACK_OFF_STEPS (sizeof BACK_OFF_MS / sizeof BACK_OFF_MS[0])

void gb_join_init(gb_join_t *j)
{
    j->fast_left = GB_JOIN_FAST_TRIES;
    j->step = 0;
}

uint32_t gb_join_on_fail(gb_join_t *j, bool was_connected, unsigned *fast_try)
{
    *fast_try = 0;
    if (!was_connected && j->fast_left > 0) {
        j->fast_left--;
        *fast_try = GB_JOIN_FAST_TRIES - j->fast_left;
        return GB_JOIN_FAST_GAP_MS;
    }
    const uint32_t ms = BACK_OFF_MS[j->step];
    if (j->step + 1u < BACK_OFF_STEPS) j->step++;
    return ms;
}

void gb_join_on_ip(gb_join_t *j) { gb_join_init(j); }
