#include "gb/gb_csi.h"

#include <math.h>

size_t gb_csi_amplitudes(const int8_t *raw, size_t len, float *out, size_t max_out)
{
    size_t n = len / 2;
    if (n > max_out) {
        n = max_out;
    }
    for (size_t k = 0; k < n; k++) {
        const float im = (float)raw[2 * k];
        const float re = (float)raw[2 * k + 1];
        out[k] = sqrtf(im * im + re * re);
    }
    return n;
}

void gb_csi_normalize(const float *in, float *out, size_t n)
{
    if (n == 0) {
        return;
    }
    float sum = 0.0f;
    for (size_t k = 0; k < n; k++) {
        sum += in[k];
    }
    const float mean = sum / (float)n;
    const float scale = (mean > 1e-6f) ? 1.0f / mean : 0.0f;
    for (size_t k = 0; k < n; k++) {
        out[k] = in[k] * scale;
    }
}

float gb_csi_rms_dist(const float *a, const float *b, size_t n)
{
    if (n == 0) {
        return 0.0f;
    }
    float acc = 0.0f;
    for (size_t k = 0; k < n; k++) {
        const float d = a[k] - b[k];
        acc += d * d;
    }
    return sqrtf(acc / (float)n);
}
