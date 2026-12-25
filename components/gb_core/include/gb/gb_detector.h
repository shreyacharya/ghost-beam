#pragma once
/* Crossing / obstruction / link detector over CSI frames. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "gb/gb_calib.h"
#include "gb/gb_csi.h"
#include "gb/gb_params.h"

typedef struct {
    uint64_t t_ms;
    uint32_t seq;
    int8_t rssi;
    size_t n;
    float amps[GB_MAX_SC]; /* raw amplitudes; the detector normalises */
} gb_meas_t;

typedef enum { GB_ST_CALIBRATING, GB_ST_IDLE, GB_ST_TRIGGERED, GB_ST_OBSTRUCTED, GB_ST_LINK_DOWN } gb_state_t;

typedef enum {
    GB_EV_NONE,
    GB_EV_CALIBRATION_DONE,
    GB_EV_CROSSING,
    GB_EV_OBSTRUCTION,
    GB_EV_OBSTRUCTION_CLEARED,
    GB_EV_LINK_LOST,
    GB_EV_LINK_RESTORED,
    GB_EV_RECALIBRATING /* obstructed for obstruct_recal_ms: learning the doorway afresh */
} gb_event_t;

typedef struct {
    uint64_t frames;
    uint64_t gaps;
    uint32_t resets;
} gb_stats_t;

/* Fields are internal. */
typedef struct {
    gb_params_t p;
    gb_calib_t cal;
    gb_baseline_t base;
    gb_state_t state;
    float score;
    float rssi_drop;
    uint8_t above_count;      /* consecutive frames above threshold */
    bool rearmed;             /* score fell to <= threshold since the last crossing */
    bool crossed;             /* at least one crossing so far */
    uint64_t last_cross_ms;
    bool above_run;
    uint64_t above_since_ms;
    bool have_ref;            /* last_frame_ms valid */
    uint64_t last_frame_ms;
    uint64_t gap_ms;          /* from the previous frame (or link hold) to this one */
    bool base_valid;          /* base came from a finished calibration still in force */
    bool have_seq;
    uint32_t last_seq;
    gb_stats_t stats;
} gb_det_t;

void gb_det_init(gb_det_t *d, const gb_params_t *p);
gb_event_t gb_det_on_frame(gb_det_t *d, const gb_meas_t *m);
gb_event_t gb_det_tick(gb_det_t *d, uint64_t now_ms);
void gb_det_recalibrate(gb_det_t *d);
/* Restart the link-timeout clock as if a frame arrived at now_ms; nothing else changes. For
 * known radio pauses (node-b's own Wi-Fi scans). */
void gb_det_hold_link(gb_det_t *d, uint64_t now_ms);
gb_state_t gb_det_state(const gb_det_t *d);
float gb_det_score(const gb_det_t *d);
float gb_det_rssi_drop(const gb_det_t *d);
gb_stats_t gb_det_stats(const gb_det_t *d);
const char *gb_event_name(gb_event_t e);
const char *gb_state_name(gb_state_t s);
