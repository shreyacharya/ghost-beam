#include "gb/gb_csvline.h"

#include <inttypes.h>
#include <stdio.h>

int gb_csv_line(char *buf, size_t cap, const gb_meas_t *m, const gb_det_t *d, bool armed)
{
    if (cap == 0) return 0;
    const int n = snprintf(buf, cap, "CSV,det,%" PRIu64 ",%" PRIu32 ",%d,%.2f,%.1f,%s,%d", m->t_ms, m->seq,
                           (int)m->rssi, (double)gb_det_score(d), (double)gb_det_rssi_drop(d),
                           gb_state_name(gb_det_state(d)), armed ? 1 : 0);
    if (n < 0) {
        buf[0] = '\0';
        return 0;
    }
    return (size_t)n < cap ? n : (int)(cap - 1);
}
