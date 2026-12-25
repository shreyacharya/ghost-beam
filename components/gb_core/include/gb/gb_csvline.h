#pragma once
/* One detector line per frame: CSV,det,<t_ms>,<seq>,<rssi>,<score>,<rssi_drop>,<state>,<armed> */
#include <stdbool.h>
#include <stddef.h>

#include "gb/gb_detector.h"

/* Returns the length written (always < cap; 0 if cap == 0); truncates safely. */
int gb_csv_line(char *buf, size_t cap, const gb_meas_t *m, const gb_det_t *d, bool armed);

/* Parse a CSV,raw line (as node-b prints it, or as tools/capture.py saves it with a PC-time
 * prefix): t_ms, seq, rssi and up to GB_MAX_SC amplitudes into m. False if it is not one. */
bool gb_csv_parse_raw(const char *line, gb_meas_t *m);
