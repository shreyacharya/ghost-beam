#pragma once
/* Phone notifications through ntfy (https:// with the certificate bundle, or plain http://). */
#include <stdbool.h>

#include "gb/gb_policy.h"

/* Start the sender task. Empty server or topic: notices are only logged ("(disabled)"). */
void gb_notify_start(const char *server, const char *topic);

/* Queue a notice (8 deep, never blocks). False, and logged, if it is full or disabled. */
bool gb_notify_send(const gb_notice_t *n);

/* Test hook: send to an unreachable address while on, to exercise the failure path. */
void gb_notify_force_fail(bool on);
