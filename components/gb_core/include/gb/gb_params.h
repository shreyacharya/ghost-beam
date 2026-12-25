#pragma once
/* Detection tuning. Bench tuning changes only gb_params_default(). */
#include <stdint.h>

typedef struct {
    uint16_t block_frames;    /* frames per calibration block */
    uint8_t steady_blocks;    /* consecutive steady blocks to finish calibration */
    float steady_eps;         /* max rms distance between steady block means */
    float noise_min;          /* floor for the measured noise */
    uint8_t smooth_frames;    /* EWMA span of the score */
    float threshold;          /* score above this = something in the beam */
    uint8_t trigger_frames;   /* consecutive frames above threshold to trigger */
    uint32_t cooldown_ms;     /* no second crossing before this */
    uint32_t obstruct_ms;     /* above threshold this long = obstruction */
    float adapt_rate;         /* baseline drift per quiet frame */
    uint32_t link_timeout_ms; /* no frame this long = link lost */
    uint32_t relink_keep_ms;  /* link back within this of the last frame: keep the baseline */
    uint32_t obstruct_recal_ms; /* obstructed this long (since the score went up) = recalibrate */
} gb_params_t;

gb_params_t gb_params_default(void);
