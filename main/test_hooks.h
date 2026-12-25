#pragma once
/* Console commands for the HIL rig (CONFIG_GB_TEST_HOOKS), typed into node-b's UART:
 *   test perturb <ms>   reshape the measured CSI like a body in the beam, for <ms>
 *   test raw on|off     print CSV,raw lines (all 64 amplitudes) next to CSV,det
 *   test notify-fail on|off  send notices to an unreachable address (failure path)
 * They prove the chain detector -> LED -> alerts without a person, not radio sensitivity.
 * With the option off, every function is a no-op. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void gb_hooks_start(void);
bool gb_hooks_raw(void);
/* If a perturbation is running at now_us, apply it to the selected amplitudes. */
void gb_hooks_apply(int64_t now_us, float *amps, size_t n);
