#include "gb/gb_detector.h"

#include <string.h>

static void restart_calibration(gb_det_t *d)
{
    gb_calib_reset(&d->cal);
    d->base_valid = false;
    d->state = GB_ST_CALIBRATING;
    d->score = 0.0f;
    d->rssi_drop = 0.0f;
    d->above_count = 0;
    d->above_run = false;
}

void gb_det_init(gb_det_t *d, const gb_params_t *p)
{
    memset(d, 0, sizeof *d);
    d->p = *p;
    gb_calib_init(&d->cal, p);
    d->state = GB_ST_CALIBRATING;
}

void gb_det_hold_link(gb_det_t *d, uint64_t now_ms)
{
    d->last_frame_ms = now_ms;
    d->have_ref = true;
}

void gb_det_recalibrate(gb_det_t *d)
{
    if (d->state == GB_ST_LINK_DOWN) { /* the next frame restores the link and recalibrates anyway */
        gb_calib_reset(&d->cal);
        d->base_valid = false;
        return;
    }
    restart_calibration(d);
}

static void track_seq(gb_det_t *d, uint32_t seq)
{
    if (d->have_seq) {
        if (seq > d->last_seq) {
            d->stats.gaps += (uint64_t)(seq - d->last_seq - 1u);
        } else {
            d->stats.resets++; /* node A restarted (or wrapped): not a loss */
        }
    }
    d->last_seq = seq;
    d->have_seq = true;
}

static bool all_zero(const float *v, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (v[i] != 0.0f) return false;
    }
    return true;
}

/* A short outage on the same layout: the room has not changed, carry on with the old baseline. */
static bool keeps_baseline(const gb_det_t *d, size_t n)
{
    return d->base_valid && n == d->base.n && d->gap_ms <= d->p.relink_keep_ms;
}

/* Calibration, link restore and layout changes: the frames that have no baseline to score against. */
static gb_event_t calibrate_or_restore(gb_det_t *d, const gb_meas_t *m, const float *norm)
{
    if (d->state == GB_ST_LINK_DOWN && keeps_baseline(d, m->n)) {
        d->state = GB_ST_IDLE; /* score, above_run and above_count were cleared at link loss */
        d->rssi_drop = 0.0f;
        return GB_EV_LINK_RESTORED;
    }
    if (d->state == GB_ST_LINK_DOWN) {
        restart_calibration(d);
        (void)gb_calib_push(&d->cal, norm, m->n, m->rssi, &d->base);
        return GB_EV_LINK_RESTORED;
    }
    if (d->state == GB_ST_CALIBRATING) {
        if (!gb_calib_push(&d->cal, norm, m->n, m->rssi, &d->base)) return GB_EV_NONE;
        d->state = GB_ST_IDLE;
        d->base_valid = true;
        return GB_EV_CALIBRATION_DONE;
    }
    /* subcarrier layout changed: the baseline no longer applies */
    restart_calibration(d);
    (void)gb_calib_push(&d->cal, norm, m->n, m->rssi, &d->base);
    return GB_EV_NONE;
}

/* EWMA of the distance from the baseline in noise units; returns this frame's raw distance. */
static float update_score(gb_det_t *d, const gb_meas_t *m, const float *norm)
{
    const float raw = gb_csi_rms_dist(norm, d->base.mean, m->n) / d->base.noise;
    const float alpha = 2.0f / ((float)d->p.smooth_frames + 1.0f);
    d->score += alpha * (raw - d->score);
    d->rssi_drop = d->base.rssi - (float)m->rssi;
    return raw;
}

/* Tracks how long the score has been above threshold; true once that reaches obstruct_ms. */
static bool obstructed(gb_det_t *d, bool above, uint64_t t_ms)
{
    if (!above) {
        d->above_run = false;
        return false;
    }
    if (!d->above_run) {
        d->above_run = true;
        d->above_since_ms = t_ms;
        return false;
    }
    return t_ms - d->above_since_ms >= d->p.obstruct_ms;
}

/* IDLE with the score above threshold: a crossing after trigger_frames, outside the cooldown. */
static gb_event_t check_crossing(gb_det_t *d, uint64_t t_ms)
{
    if (d->above_count < UINT8_MAX) d->above_count++;
    const bool cooled = !d->crossed || t_ms - d->last_cross_ms >= d->p.cooldown_ms;
    if (d->above_count < d->p.trigger_frames || !cooled) return GB_EV_NONE;
    d->state = GB_ST_TRIGGERED;
    d->crossed = true;
    d->last_cross_ms = t_ms;
    d->above_count = 0;
    return GB_EV_CROSSING;
}

/* Quiet IDLE frame: let the baseline follow slow changes in the room. */
static void adapt_baseline(gb_det_t *d, const float *norm, size_t n, float raw)
{
    d->above_count = 0;
    if (raw > d->p.threshold) return; /* a frame that itself looks like a body never enters the baseline */
    const float a = d->p.adapt_rate;
    for (size_t i = 0; i < n; i++) {
        d->base.mean[i] = d->base.mean[i] * (1.0f - a) + norm[i] * a;
    }
}

/* Counts the frame; false if it carries no usable amplitudes (it is otherwise ignored). */
static bool accept_frame(gb_det_t *d, const gb_meas_t *m)
{
    d->stats.frames++;
    track_seq(d, m->seq);
    if (m->n == 0 || m->n > GB_MAX_SC || all_zero(m->amps, m->n)) return false;
    d->gap_ms = d->have_ref && m->t_ms > d->last_frame_ms ? m->t_ms - d->last_frame_ms : 0;
    d->last_frame_ms = m->t_ms;
    d->have_ref = true;
    return true;
}

static bool has_baseline(const gb_det_t *d, size_t n)
{
    return d->state != GB_ST_LINK_DOWN && d->state != GB_ST_CALIBRATING && n == d->base.n;
}

/* OBSTRUCTED: stays until the score falls back to the threshold, or for obstruct_recal_ms after
 * the score went up; then whatever is there becomes the new empty doorway. */
static gb_event_t clear_obstruction(gb_det_t *d, bool above, uint64_t t_ms)
{
    if (above && t_ms - d->above_since_ms >= d->p.obstruct_recal_ms) {
        restart_calibration(d);
        return GB_EV_RECALIBRATING;
    }
    if (above) return GB_EV_NONE;
    d->state = GB_ST_IDLE;
    d->above_run = false;
    d->above_count = 0;
    return GB_EV_OBSTRUCTION_CLEARED;
}

gb_event_t gb_det_on_frame(gb_det_t *d, const gb_meas_t *m)
{
    if (!accept_frame(d, m)) return GB_EV_NONE;
    float norm[GB_MAX_SC];
    gb_csi_normalize(m->amps, norm, m->n);
    if (!has_baseline(d, m->n)) return calibrate_or_restore(d, m, norm);

    const float raw = update_score(d, m, norm);
    const bool above = d->score > d->p.threshold;
    if (d->state == GB_ST_OBSTRUCTED) return clear_obstruction(d, above, m->t_ms);
    if (obstructed(d, above, m->t_ms)) {
        d->state = GB_ST_OBSTRUCTED;
        return GB_EV_OBSTRUCTION;
    }
    if (d->state == GB_ST_TRIGGERED) {
        if (above) return GB_EV_NONE;
        d->state = GB_ST_IDLE; /* score back down: re-armed for the next crossing */
    }
    if (above) return check_crossing(d, m->t_ms);
    adapt_baseline(d, norm, m->n, raw);
    return GB_EV_NONE;
}

gb_event_t gb_det_tick(gb_det_t *d, uint64_t now_ms)
{
    if (!d->have_ref) { /* no frame yet: start the link clock now */
        d->have_ref = true;
        d->last_frame_ms = now_ms;
        return GB_EV_NONE;
    }
    if (d->state != GB_ST_LINK_DOWN && now_ms > d->last_frame_ms &&
        now_ms - d->last_frame_ms > d->p.link_timeout_ms) {
        d->state = GB_ST_LINK_DOWN;
        d->score = 0.0f;
        d->above_run = false;
        d->above_count = 0;
        return GB_EV_LINK_LOST;
    }
    return GB_EV_NONE;
}

gb_state_t gb_det_state(const gb_det_t *d) { return d->state; }
float gb_det_score(const gb_det_t *d) { return d->score; }
float gb_det_rssi_drop(const gb_det_t *d) { return d->rssi_drop; }
gb_stats_t gb_det_stats(const gb_det_t *d) { return d->stats; }

const char *gb_event_name(gb_event_t e)
{
    static const char *const names[] = {"NONE", "CALIBRATION_DONE", "CROSSING", "OBSTRUCTION",
                                        "OBSTRUCTION_CLEARED", "LINK_LOST", "LINK_RESTORED", "RECALIBRATING"};
    return (unsigned)e < sizeof names / sizeof names[0] ? names[e] : "?";
}

const char *gb_state_name(gb_state_t s)
{
    static const char *const names[] = {"CALIBRATING", "IDLE", "TRIGGERED", "OBSTRUCTED", "LINK_DOWN"};
    return (unsigned)s < sizeof names / sizeof names[0] ? names[s] : "?";
}
