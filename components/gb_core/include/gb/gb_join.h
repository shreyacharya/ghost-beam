#pragma once
/* node-b's Wi-Fi join retry timing. An access point that still holds the board's association
 * from before a reset refuses the first auth, so a join that has not reached an IP yet is retried
 * GB_JOIN_FAST_TRIES times, GB_JOIN_FAST_GAP_MS apart. After that, and after losing a joined
 * link, retries back off 30 s, 60 s, 120 s, then every 300 s (each one scans and takes the radio
 * off the beacon channel). An IP resets both. */
#include <stdbool.h>
#include <stdint.h>

#define GB_JOIN_FAST_TRIES 5u
#define GB_JOIN_FAST_GAP_MS 2000u

typedef struct {
    uint8_t fast_left;
    uint8_t step;
} gb_join_t;

void gb_join_init(gb_join_t *j);
/* A join attempt ended in a disconnect; was_connected: the link had an IP until now. Returns ms
 * until the next attempt; *fast_try is the quick retry's number (1..GB_JOIN_FAST_TRIES), else 0. */
uint32_t gb_join_on_fail(gb_join_t *j, bool was_connected, unsigned *fast_try);
void gb_join_on_ip(gb_join_t *j);
