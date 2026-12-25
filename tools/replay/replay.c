/* Run gb_core's detector over a recorded CSV,raw file, the way node-b does on the board.
 *   gb_replay <raw.csv> [threshold]
 * Prints each event with its time, then a summary (frames, events, score percentiles), so
 * gb_params_default() can be tuned against real recordings from the rig. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gb/gb_csvline.h"
#include "gb/gb_detector.h"

#define HIST_BINS 400 /* score histogram, 0.05 per bin, 0..20 */

static float pct(const unsigned long *hist, unsigned long total, double q)
{
    unsigned long want = (unsigned long)(q * (double)total), seen = 0;
    for (int i = 0; i < HIST_BINS; i++) {
        seen += hist[i];
        if (seen > want) return (float)i * 0.05f;
    }
    return 20.0f;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s <raw.csv> [threshold]\n", argv[0]);
        return 2;
    }
    FILE *in = fopen(argv[1], "r");
    if (in == NULL) {
        perror(argv[1]);
        return 2;
    }
    gb_params_t p = gb_params_default();
    if (argc > 2) p.threshold = strtof(argv[2], NULL);
    static gb_det_t det;
    gb_det_init(&det, &p);

    static char line[2048];
    static unsigned long hist[HIST_BINS];
    unsigned long scored = 0, counts[7] = {0};
    float max_score = 0.0f;
    gb_meas_t raw, m;
    while (fgets(line, sizeof line, in)) {
        if (!gb_csv_parse_raw(line, &raw)) continue;
        m = raw;
        m.n = gb_csi_select(raw.amps, raw.n, m.amps);
        const gb_event_t ev = gb_det_tick(&det, m.t_ms) != GB_EV_NONE ? GB_EV_LINK_LOST : gb_det_on_frame(&det, &m);
        if (ev == GB_EV_LINK_LOST) { /* a gap in the recording: count it, then feed the frame */
            counts[ev]++;
            printf("%10.3f s  %s\n", (double)m.t_ms / 1000.0, gb_event_name(ev));
            const gb_event_t ev2 = gb_det_on_frame(&det, &m);
            counts[ev2]++;
            if (ev2 != GB_EV_NONE) printf("%10.3f s  %s\n", (double)m.t_ms / 1000.0, gb_event_name(ev2));
        } else {
            counts[ev]++;
            if (ev != GB_EV_NONE) printf("%10.3f s  %s\n", (double)m.t_ms / 1000.0, gb_event_name(ev));
        }
        const gb_state_t st = gb_det_state(&det);
        if (st == GB_ST_IDLE || st == GB_ST_TRIGGERED || st == GB_ST_OBSTRUCTED) {
            const float s = gb_det_score(&det);
            int bin = (int)(s / 0.05f);
            hist[bin < 0 ? 0 : bin >= HIST_BINS ? HIST_BINS - 1 : bin]++;
            scored++;
            if (s > max_score) max_score = s;
        }
    }
    fclose(in);
    const gb_stats_t st = gb_det_stats(&det);
    printf("frames=%llu gaps=%llu resets=%lu threshold=%.2f\n", (unsigned long long)st.frames,
           (unsigned long long)st.gaps, (unsigned long)st.resets, (double)p.threshold);
    printf("calibrations=%lu crossings=%lu obstructions=%lu link_lost=%lu\n", counts[GB_EV_CALIBRATION_DONE],
           counts[GB_EV_CROSSING], counts[GB_EV_OBSTRUCTION], counts[GB_EV_LINK_LOST]);
    if (scored) {
        printf("score p50=%.2f p99=%.2f p99.9=%.2f max=%.2f (over %lu frames after calibration)\n",
               (double)pct(hist, scored, 0.50), (double)pct(hist, scored, 0.99), (double)pct(hist, scored, 0.999),
               (double)max_score, scored);
    } else {
        printf("never calibrated\n");
    }
    return 0;
}
