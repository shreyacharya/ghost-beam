#include "gb/gb_calib.h"

#include <string.h>

static void clear_block(gb_calib_t *c)
{
    memset(c->block_sum, 0, sizeof c->block_sum);
    c->block_rssi = 0.0f;
    c->block_ff = 0.0f;
    c->block_ff_count = 0;
    c->block_count = 0;
}

void gb_calib_reset(gb_calib_t *c)
{
    const gb_params_t p = c->p;
    memset(c, 0, sizeof *c);
    c->p = p;
}

void gb_calib_init(gb_calib_t *c, const gb_params_t *p)
{
    c->p = *p;
    gb_calib_reset(c);
}

/* Chain restarts from the given block mean (the newest block). */
static void start_chain(gb_calib_t *c, const float *block_mean, float rssi)
{
    memcpy(c->chain_sum, block_mean, c->n * sizeof(float));
    c->chain_rssi = rssi;
    c->chain_ff = c->block_ff;
    c->chain_ff_count = c->block_ff_count;
    c->chain_len = 1;
}

bool gb_calib_push(gb_calib_t *c, const float *norm, size_t n, int8_t rssi, gb_baseline_t *out)
{
    if (c->done || n == 0 || n > GB_MAX_SC) {
        return false;
    }
    if (n != c->n) { /* different subcarrier count: everything so far is not comparable */
        gb_calib_reset(c);
        c->n = n;
    }

    if (c->have_prev_frame) {
        c->block_ff += gb_csi_rms_dist(c->prev_frame, norm, n);
        c->block_ff_count++;
    }
    memcpy(c->prev_frame, norm, n * sizeof(float));
    c->have_prev_frame = true;

    for (size_t i = 0; i < n; i++) {
        c->block_sum[i] += norm[i];
    }
    c->block_rssi += (float)rssi;
    if (++c->block_count < c->p.block_frames) {
        return false;
    }

    /* Block complete. */
    float mean[GB_MAX_SC];
    for (size_t i = 0; i < n; i++) {
        mean[i] = c->block_sum[i] / (float)c->block_count;
    }
    const float block_rssi = c->block_rssi / (float)c->block_count;

    if (c->have_prev_block && gb_csi_rms_dist(mean, c->prev_block, n) <= c->p.steady_eps) {
        for (size_t i = 0; i < n; i++) {
            c->chain_sum[i] += mean[i];
        }
        c->chain_rssi += block_rssi;
        c->chain_ff += c->block_ff;
        c->chain_ff_count += c->block_ff_count;
        c->chain_len++;
    } else {
        start_chain(c, mean, block_rssi);
    }
    memcpy(c->prev_block, mean, n * sizeof(float));
    c->have_prev_block = true;
    clear_block(c);

    if (c->chain_len < c->p.steady_blocks) {
        return false;
    }
    memset(out, 0, sizeof *out);
    for (size_t i = 0; i < n; i++) {
        out->mean[i] = c->chain_sum[i] / (float)c->chain_len;
    }
    out->n = n;
    out->rssi = c->chain_rssi / (float)c->chain_len;
    const float ff = c->chain_ff_count ? c->chain_ff / (float)c->chain_ff_count : 0.0f;
    out->noise = ff > c->p.noise_min ? ff : c->p.noise_min;
    c->done = true;
    return true;
}
