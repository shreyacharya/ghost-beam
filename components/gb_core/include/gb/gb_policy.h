#pragma once
/* Which detector and arming events become phone notices, and when. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "gb/gb_arming.h"
#include "gb/gb_detector.h"

#define GB_CROSSING_RATE_MS 30000u
#define GB_LINK_NOTICE_DELAY_MS 10000u

typedef struct {
    char title[32];
    char message[96];
    uint8_t priority; /* ntfy 1-5 */
} gb_notice_t;

typedef struct {
    bool crossing_sent;
    uint64_t last_crossing_ms;
    bool loss_pending;
    uint64_t loss_ms;
    bool loss_sent;
} gb_policy_t;

void gb_policy_init(gb_policy_t *p);
bool gb_policy_on_event(gb_policy_t *p, gb_event_t e, uint64_t now_ms, bool armed, gb_notice_t *out);
bool gb_policy_on_arm(gb_policy_t *p, gb_arm_event_t e, gb_notice_t *out);
bool gb_policy_tick(gb_policy_t *p, uint64_t now_ms, gb_notice_t *out);
void gb_policy_started(bool armed, gb_notice_t *out);

/* "<server>/<topic>" without a doubled slash. False (and buf emptied) if it does not fit or
 * either part is empty. */
bool gb_ntfy_url(char *buf, size_t cap, const char *server, const char *topic);
