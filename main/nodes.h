#pragma once

/* Role entry points, called from app_main by CONFIG_GB_ROLE_*. Never return. */
void node_a_run(void);
void node_b_run(void);

/* Status LED on CONFIG_GB_LED_GPIO. */
void led_init(void);
void led_toggle(void);
