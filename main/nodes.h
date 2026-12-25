#pragma once

#include "led.h"

/* Role entry points, called from app_main by CONFIG_GB_ROLE_*. Never return. */
void node_a_run(void);
void node_b_run(void);
