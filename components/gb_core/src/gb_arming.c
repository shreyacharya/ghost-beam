#include "gb/gb_arming.h"

void gb_arm_init(gb_arm_t *a, bool start_armed)
{
    a->state = start_armed ? GB_ARM_ARMED : GB_ARM_DISARMED;
    a->exit_start_ms = 0;
}

gb_arm_event_t gb_arm_toggle(gb_arm_t *a, uint64_t now_ms)
{
    if (a->state == GB_ARM_DISARMED) {
        a->state = GB_ARM_EXIT_DELAY;
        a->exit_start_ms = now_ms;
        return GB_ARM_EV_EXIT_DELAY_STARTED;
    }
    a->state = GB_ARM_DISARMED;
    return GB_ARM_EV_DISARMED;
}

gb_arm_event_t gb_arm_tick(gb_arm_t *a, uint64_t now_ms)
{
    if (a->state == GB_ARM_EXIT_DELAY && now_ms - a->exit_start_ms >= GB_EXIT_DELAY_MS) {
        a->state = GB_ARM_ARMED;
        return GB_ARM_EV_ARMED;
    }
    return GB_ARM_EV_NONE;
}

gb_arm_state_t gb_arm_state(const gb_arm_t *a) { return a->state; }
bool gb_arm_is_armed(const gb_arm_t *a) { return a->state == GB_ARM_ARMED; }
bool gb_arm_persisted(const gb_arm_t *a) { return a->state != GB_ARM_DISARMED; }

const char *gb_arm_event_name(gb_arm_event_t e)
{
    static const char *const names[] = {"NONE", "EXIT_DELAY_STARTED", "ARMED", "DISARMED"};
    return (unsigned)e < sizeof names / sizeof names[0] ? names[e] : "?";
}
