#pragma once
/* Arm/disarm with a 30 s exit delay. */
#include <stdbool.h>
#include <stdint.h>

#define GB_EXIT_DELAY_MS 30000u

typedef enum { GB_ARM_DISARMED, GB_ARM_EXIT_DELAY, GB_ARM_ARMED } gb_arm_state_t;
typedef enum { GB_ARM_EV_NONE, GB_ARM_EV_EXIT_DELAY_STARTED, GB_ARM_EV_ARMED, GB_ARM_EV_DISARMED } gb_arm_event_t;

typedef struct {
    gb_arm_state_t state;
    uint64_t exit_start_ms;
} gb_arm_t;

void gb_arm_init(gb_arm_t *a, bool start_armed);
gb_arm_event_t gb_arm_toggle(gb_arm_t *a, uint64_t now_ms);
gb_arm_event_t gb_arm_tick(gb_arm_t *a, uint64_t now_ms);
gb_arm_state_t gb_arm_state(const gb_arm_t *a);
bool gb_arm_is_armed(const gb_arm_t *a);  /* only ARMED */
bool gb_arm_persisted(const gb_arm_t *a); /* EXIT_DELAY or ARMED: what to keep across a reboot */
const char *gb_arm_event_name(gb_arm_event_t e);
