#include "gb/gb_detector.h"

#include <string.h>

static void restart_calibration(gb_det_t *d)
{
    gb_calib_reset(&d->cal);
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

void gb_det_recalibrate(gb_det_t *d)
{
    if (d->state == GB_ST_LINK_DOWN) { /* the next frame restores the link and recalibrates anyway */
        gb_calib_reset(&d->cal);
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

gb_event_t gb_det_on_frame(gb_det_t *d, const gb_meas_t *m)
{
    d->stats.frames++;
    track_seq(d, m->seq);
    if (m->n == 0 || m->n > GB_MAX_SC || all_zero(m->amps, m->n)) {
        return GB_EV_NONE;
    }
    d->last_frame_ms = m->t_ms;
    d->have_ref = true;

    float norm[GB_MAX_SC];
    gb_csi_normalize(m->amps, norm, m->n);

    if (d->state == GB_ST_LINK_DOWN) {
        restart_calibration(d);
        (void)gb_calib_push(&d->cal, norm, m->n, m->rssi, &d->base);
        return GB_EV_LINK_RESTORED;
    }
    if (d->state == GB_ST_CALIBRATING) {
        if (gb_calib_push(&d->cal, norm, m->n, m->rssi, &d->base)) {
            d->state = GB_ST_IDLE;
            return GB_EV_CALIBRATION_DONE;
        }
        return GB_EV_NONE;
    }
    if (m->n != d->base.n) { /* subcarrier layout changed: the baseline no longer applies */
        restart_calibration(d);
        (void)gb_calib_push(&d->cal, norm, m->n, m->rssi, &d->base);
        return GB_EV_NONE;
    }

    const float raw = gb_csi_rms_dist(norm, d->base.mean, m->n) / d->base.noise;
    const float alpha = 2.0f / ((float)d->p.smooth_frames + 1.0f);
    d->score += alpha * (raw - d->score);
    d->rssi_drop = d->base.rssi - (float)m->rssi;
    const bool above = d->score > d->p.threshold;

    if (d->state == GB_ST_OBSTRUCTED) {
        if (above) return GB_EV_NONE;
        d->state = GB_ST_IDLE;
        d->above_run = false;
        d->above_count = 0;
        return GB_EV_OBSTRUCTION_CLEARED;
    }

    if (above) {
        if (!d->above_run) {
            d->above_run = true;
            d->above_since_ms = m->t_ms;
        } else if (m->t_ms - d->above_since_ms >= d->p.obstruct_ms) {
            d->state = GB_ST_OBSTRUCTED;
            return GB_EV_OBSTRUCTION;
        }
    } else {
        d->above_run = false;
    }

    if (d->state == GB_ST_TRIGGERED) {
        if (above) return GB_EV_NONE;
        d->state = GB_ST_IDLE; /* score back down: re-armed for the next crossing */
    }

    /* IDLE */
    if (above) {
        if (d->above_count < UINT8_MAX) d->above_count++;
        const bool cooled = !d->crossed || m->t_ms - d->last_cross_ms >= d->p.cooldown_ms;
        if (d->above_count >= d->p.trigger_frames && cooled) {
            d->state = GB_ST_TRIGGERED;
            d->crossed = true;
            d->last_cross_ms = m->t_ms;
            d->above_count = 0;
            return GB_EV_CROSSING;
        }
        return GB_EV_NONE;
    }
    d->above_count = 0;
    if (raw <= d->p.threshold) { /* a frame that itself looks like a body never enters the baseline */
        const float a = d->p.adapt_rate;
        for (size_t i = 0; i < m->n; i++) {
            d->base.mean[i] = d->base.mean[i] * (1.0f - a) + norm[i] * a;
        }
    }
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
                                        "OBSTRUCTION_CLEARED", "LINK_LOST", "LINK_RESTORED"};
    return (unsigned)e < sizeof names / sizeof names[0] ? names[e] : "?";
}

const char *gb_state_name(gb_state_t s)
{
    static const char *const names[] = {"CALIBRATING", "IDLE", "TRIGGERED", "OBSTRUCTED", "LINK_DOWN"};
    return (unsigned)s < sizeof names / sizeof names[0] ? names[s] : "?";
}
