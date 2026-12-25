#pragma once
/* node-b's Wi-Fi join retry timing. An access point that still holds the board's association
 * from before a reset refuses the first auth, so a join that has not reached an IP yet is retried
 * GB_JOIN_FAST_TRIES times, GB_JOIN_FAST_GAP_MS apart. After that, and after losing a joined
 * link, retries back off 30 s, 60 s, 120 s, then every 300 s (each one scans and takes the radio
 * off the beacon channel). An IP resets both.
 *
 * Also which channel an attempt scans: the one joined last (kept across resets) is tried alone,
 * until it turns out the network is no longer there. */
#include <stdbool.h>
#include <stdint.h>

#define GB_JOIN_FAST_TRIES 5u
#define GB_JOIN_FAST_GAP_MS 2000u
#define GB_JOIN_MAX_CHANNEL 13u
#define GB_JOIN_REASON_NO_AP 201 /* ESP-IDF's WIFI_REASON_NO_AP_FOUND */

typedef struct {
    uint8_t fast_left;
    uint8_t step;
} gb_join_t;

void gb_join_init(gb_join_t *j);
/* A join attempt ended in a disconnect; was_connected: the link had an IP until now. Returns ms
 * until the next attempt; *fast_try is the quick retry's number (1..GB_JOIN_FAST_TRIES), else 0. */
uint32_t gb_join_on_fail(gb_join_t *j, bool was_connected, unsigned *fast_try);
void gb_join_on_ip(gb_join_t *j);
/* The one channel an attempt should scan: saved (1..GB_JOIN_MAX_CHANNEL) unless the hint was
 * dropped this boot; 0 = scan all channels. */
uint8_t gb_join_scan_channel(uint8_t saved, bool hint_dropped);
/* True if an attempt on the saved channel that failed with this reason means it is stale. */
bool gb_join_drop_hint(int reason);
