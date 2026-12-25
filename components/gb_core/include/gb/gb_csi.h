#pragma once
/* CSI (Channel State Information) maths: raw buffer -> amplitudes -> shape. */
#include <stddef.h>
#include <stdint.h>

#define GB_MAX_SC 64 /* subcarriers kept per frame */

/* ESP32 CSI is (imag, real) int8 pairs, one per subcarrier. Writes sqrtf(i*i + r*r)
 * for each whole pair, at most max_out values; a trailing odd byte is ignored.
 * Returns the number of amplitudes written. */
size_t gb_csi_amplitudes(const int8_t *raw, size_t len, float *out, size_t max_out);

/* out = in / mean(in), which cancels the radio's automatic gain changes.
 * If the mean is <= 1e-6 (no signal), out is all zeros. in == out is allowed. */
void gb_csi_normalize(const float *in, float *out, size_t n);

/* sqrtf(mean((a[i] - b[i])^2)); 0 for n == 0. */
float gb_csi_rms_dist(const float *a, const float *b, size_t n);

/* From a 64-amplitude L-LTF frame keep the 51 usable subcarriers: indices 2-26 and 38-63.
 * Drops DC (0), the guard band (27-37) and index 1, which lies in the first CSI word the
 * ESP32 flags as invalid on some frames. n != 64 -> returns 0. out needs 51 floats. */
#define GB_SELECTED_SC 51
size_t gb_csi_select(const float *amps64, size_t n, float *out);
