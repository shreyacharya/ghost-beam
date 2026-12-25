#include "gb/gb_csvline.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

bool gb_csv_parse_raw(const char *line, gb_meas_t *m)
{
    const char *p = strstr(line, "CSV,raw,");
    if (p == NULL) return false;
    p += 8;
    char *end;
    const unsigned long long t = strtoull(p, &end, 10);
    if (end == p || *end != ',') return false;
    p = end + 1;
    const unsigned long seq = strtoul(p, &end, 10);
    if (end == p || *end != ',') return false;
    p = end + 1;
    const long rssi = strtol(p, &end, 10);
    if (end == p) return false;
    m->t_ms = (uint64_t)t;
    m->seq = (uint32_t)seq;
    m->rssi = (int8_t)rssi;
    m->n = 0;
    while (*end == ',' && m->n < GB_MAX_SC) {
        p = end + 1;
        const float v = strtof(p, &end);
        if (end == p) break;
        m->amps[m->n++] = v;
    }
    return m->n > 0;
}
