#include "gb/gb_policy.h"

#include <stdio.h>
#include <string.h>

static bool notice(gb_notice_t *out, const char *title, const char *message, uint8_t priority)
{
    snprintf(out->title, sizeof out->title, "%s", title);
    snprintf(out->message, sizeof out->message, "%s", message);
    out->priority = priority;
    return true;
}

void gb_policy_init(gb_policy_t *p) { memset(p, 0, sizeof *p); }

/* Notices about the doorway itself: sent whether armed or not. */
static bool doorway_notice(gb_event_t e, gb_notice_t *out)
{
    switch (e) {
    case GB_EV_OBSTRUCTION:
        return notice(out, "Obstruction", "Something has been in the doorway for 30 s", 4);
    case GB_EV_OBSTRUCTION_CLEARED:
        return notice(out, "Obstruction cleared", "The doorway is clear again", 3);
    case GB_EV_RECALIBRATING:
        return notice(out, "Doorway changed",
                      "Something stayed in the doorway for 5 min; learning it as the new empty doorway", 4);
    default:
        return false;
    }
}

bool gb_policy_on_event(gb_policy_t *p, gb_event_t e, uint64_t now_ms, bool armed, gb_notice_t *out)
{
    switch (e) {
    case GB_EV_CROSSING:
        if (!armed) return false;
        if (p->crossing_sent && now_ms - p->last_crossing_ms < GB_CROSSING_RATE_MS) return false;
        p->crossing_sent = true;
        p->last_crossing_ms = now_ms;
        return notice(out, "Doorway crossing", "Someone walked through the doorway", 4);
    case GB_EV_LINK_LOST:
        p->loss_pending = true;
        p->loss_ms = now_ms;
        p->loss_sent = false;
        return false;
    case GB_EV_LINK_RESTORED: {
        const bool sent = p->loss_sent;
        p->loss_pending = false;
        p->loss_sent = false;
        return sent ? notice(out, "Link restored", "Beacon back; recalibrating", 3) : false;
    }
    default:
        return doorway_notice(e, out);
    }
}

bool gb_policy_on_arm(gb_policy_t *p, gb_arm_event_t e, gb_notice_t *out)
{
    (void)p;
    switch (e) {
    case GB_ARM_EV_ARMED:
        return notice(out, "Armed", "Crossing alerts are on", 3);
    case GB_ARM_EV_DISARMED:
        return notice(out, "Disarmed", "Crossing alerts are off", 3);
    default:
        return false;
    }
}

bool gb_policy_tick(gb_policy_t *p, uint64_t now_ms, gb_notice_t *out)
{
    if (p->loss_pending && now_ms - p->loss_ms >= GB_LINK_NOTICE_DELAY_MS) {
        p->loss_pending = false;
        p->loss_sent = true;
        return notice(out, "Link lost", "No beacon from node A for 10 s", 5);
    }
    return false;
}

void gb_policy_started(bool armed, gb_notice_t *out)
{
    notice(out, "Sensor started", armed ? "armed" : "disarmed", 3);
}

bool gb_ntfy_url(char *buf, size_t cap, const char *server, const char *topic)
{
    if (cap == 0) return false;
    buf[0] = '\0';
    size_t n = strlen(server);
    if (n == 0 || topic[0] == '\0') return false;
    const bool slash = server[n - 1] == '/';
    const int len = snprintf(buf, cap, "%s%s%s", server, slash ? "" : "/", topic);
    if (len < 0 || (size_t)len >= cap) {
        buf[0] = '\0';
        return false;
    }
    return true;
}
