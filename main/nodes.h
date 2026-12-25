#pragma once

/* Role entry points, called from app_main by CONFIG_GB_ROLE_*. Never return. */
void node_a_run(void);
void node_b_run(void);

/* Blink CONFIG_GB_LED_GPIO at 1 Hz forever. */
void blink_forever(void);
