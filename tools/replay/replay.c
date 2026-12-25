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

typedef struct {
    unsigned long counts[GB_EV_RECALIBRATING + 1];
    unsigned long hist[HIST_BINS];
    unsigned long scored;
    float max_score;
} replay_stats_t;

static void report(replay_stats_t *r, gb_event_t ev, uint64_t t_ms)
{
    r->counts[ev]++;
    if (ev != GB_EV_NONE) printf("%10.3f s  %s\n", (double)t_ms / 1000.0, gb_event_name(ev));
}

/* Score distribution over the frames the detector actually scored. */
static void record_score(replay_stats_t *r, const gb_det_t *det)
{
    const gb_state_t st = gb_det_state(det);
    if (st != GB_ST_IDLE && st != GB_ST_TRIGGERED && st != GB_ST_OBSTRUCTED) return;
    const float s = gb_det_score(det);
    const int bin = (int)(s / 0.05f);
    r->hist[bin < 0 ? 0 : bin >= HIST_BINS ? HIST_BINS - 1 : bin]++;
    r->scored++;
    if (s > r->max_score) r->max_score = s;
}

/* One recorded frame, the way node-b handles it: link check first, then the detector. */
static void replay_frame(gb_det_t *det, replay_stats_t *r, const gb_meas_t *raw)
{
    gb_meas_t m = *raw;
    m.n = gb_csi_select(raw->amps, raw->n, m.amps);
    const gb_event_t tick = gb_det_tick(det, m.t_ms); /* a gap in the recording */
    if (tick != GB_EV_NONE) report(r, tick, m.t_ms);
    report(r, gb_det_on_frame(det, &m), m.t_ms);
    record_score(r, det);
}

static void print_summary(const gb_det_t *det, const replay_stats_t *r, float threshold)
{
    const gb_stats_t st = gb_det_stats(det);
    printf("frames=%llu gaps=%llu resets=%lu threshold=%.2f\n", (unsigned long long)st.frames,
           (unsigned long long)st.gaps, (unsigned long)st.resets, (double)threshold);
    printf("calibrations=%lu crossings=%lu obstructions=%lu link_lost=%lu\n", r->counts[GB_EV_CALIBRATION_DONE],
           r->counts[GB_EV_CROSSING], r->counts[GB_EV_OBSTRUCTION], r->counts[GB_EV_LINK_LOST]);
    if (r->scored == 0) {
        printf("never calibrated\n");
        return;
    }
    printf("score p50=%.2f p99=%.2f p99.9=%.2f max=%.2f (over %lu frames after calibration)\n",
           (double)pct(r->hist, r->scored, 0.50), (double)pct(r->hist, r->scored, 0.99),
           (double)pct(r->hist, r->scored, 0.999), (double)r->max_score, r->scored);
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
    static replay_stats_t r;
    static char line[2048];
    gb_meas_t raw;
    gb_det_init(&det, &p);
    while (fgets(line, sizeof line, in)) {
        if (gb_csv_parse_raw(line, &raw)) replay_frame(&det, &r, &raw);
    }
    fclose(in);
    print_summary(&det, &r, p.threshold);
    return 0;
}
