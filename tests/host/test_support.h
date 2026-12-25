#pragma once
/* Synthetic CSI frames for host tests. */
#include <stddef.h>
#include <stdint.h>

#include "gb/gb_csi.h"

/* out = base + deterministic jitter in [-jitter, +jitter] (LCG seeded by k and index), normalised. */
static inline void make_frame(const float *base, size_t n, float jitter, uint32_t k, float *out)
{
    for (size_t i = 0; i < n; i++) {
        uint32_t s = k * 2654435761u + (uint32_t)i * 40503u + 12345u;
        s = s * 1103515245u + 12345u;
        s = s * 1103515245u + 12345u;
        const float u = (float)(s >> 8) / 16777216.0f; /* [0, 1) */
        out[i] = base[i] + jitter * (2.0f * u - 1.0f);
    }
    gb_csi_normalize(out, out, n);
}

/* Two different "rooms": a gentle ramp and a wavy pattern. */
static inline void pattern_a(float *v, size_t n)
{
    for (size_t i = 0; i < n; i++) v[i] = 1.0f + 0.01f * (float)i;
}

static inline void pattern_b(float *v, size_t n)
{
    for (size_t i = 0; i < n; i++) v[i] = (i % 8 < 4) ? 2.0f : 0.5f;
}
