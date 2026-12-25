#pragma once
/* Streaming calibration: learns the empty doorway once the room is steady. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "gb/gb_csi.h"
#include "gb/gb_params.h"

typedef struct {
    float mean[GB_MAX_SC]; /* normalised amplitudes of the empty doorway */
    size_t n;              /* subcarriers used */
    float noise;           /* typical frame-to-frame rms distance (>= noise_min) */
    float rssi;            /* mean RSSI, dBm */
} gb_baseline_t;

/* Fields are internal; declared here so callers can own it without malloc. */
typedef struct {
    gb_params_t p;
    size_t n;
    bool done;
    /* current block */
    float block_sum[GB_MAX_SC];
    float block_rssi;
    float block_ff;
    uint32_t block_ff_count;
    uint16_t block_count;
    /* previous frame and block */
    float prev_frame[GB_MAX_SC];
    bool have_prev_frame;
    float prev_block[GB_MAX_SC];
    bool have_prev_block;
    /* chain of steady blocks */
    float chain_sum[GB_MAX_SC];
    float chain_rssi;
    float chain_ff;
    uint32_t chain_ff_count;
    uint8_t chain_len;
} gb_calib_t;

void gb_calib_init(gb_calib_t *c, const gb_params_t *p);

/* Feed one normalised frame. Returns true once, when calibration completes, and fills out. */
bool gb_calib_push(gb_calib_t *c, const float *norm, size_t n, int8_t rssi, gb_baseline_t *out);

/* Start over (keeps the parameters). */
void gb_calib_reset(gb_calib_t *c);
