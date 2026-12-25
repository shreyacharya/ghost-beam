#pragma once
/* node-a channel following: after GB_CHAN_FAILS_TO_SEARCH sends in a row without an ACK,
 * try channels 1-13, one beacon each, and stay on the first that is ACKed. */
#include <stdbool.h>
#include <stdint.h>

#define GB_CHAN_FAILS_TO_SEARCH 20u
#define GB_CHAN_MAX 13u

typedef struct {
    uint8_t channel;
    uint32_t fails;
    bool searching;
} gb_chan_t;

void gb_chan_init(gb_chan_t *c, uint8_t channel);
/* Report the result of the last beacon (sent on c->channel). Returns the channel for the next
 * beacon; *found is set true when a search has just ended on that channel. */
uint8_t gb_chan_on_result(gb_chan_t *c, bool acked, bool *found);
