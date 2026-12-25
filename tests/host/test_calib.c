#include <math.h>
#include <string.h>

#include "gb/gb_calib.h"
#include "test_support.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static gb_params_t P;
static gb_calib_t C;
static gb_baseline_t B;
static float A[GB_MAX_SC], Bp[GB_MAX_SC], F[GB_MAX_SC];

/* Push frames k0..k1-1 of base; returns the 1-based frame number that completed, or 0. */
static uint32_t push_range(const float *base, size_t n, float jitter, uint32_t k0, uint32_t k1)
{
    for (uint32_t k = k0; k < k1; k++) {
        make_frame(base, n, jitter, k, F);
        if (gb_calib_push(&C, F, n, -50, &B)) return k + 1;
    }
    return 0;
}

static void start(void)
{
    P = gb_params_default();
    gb_calib_init(&C, &P);
    pattern_a(A, GB_MAX_SC);
    pattern_b(Bp, GB_MAX_SC);
}

static void test_params_default(void)
{
    gb_params_t p = gb_params_default();
    TEST_ASSERT_EQUAL_UINT16(100, p.block_frames);
    TEST_ASSERT_EQUAL_UINT8(10, p.steady_blocks);
    TEST_ASSERT_EQUAL_FLOAT(0.05f, p.steady_eps);
    TEST_ASSERT_EQUAL_FLOAT(0.01f, p.noise_min);
    TEST_ASSERT_EQUAL_UINT8(10, p.smooth_frames);
    TEST_ASSERT_EQUAL_FLOAT(3.0f, p.threshold);
    TEST_ASSERT_EQUAL_UINT8(3, p.trigger_frames);
    TEST_ASSERT_EQUAL_UINT32(2000, p.cooldown_ms);
    TEST_ASSERT_EQUAL_UINT32(30000, p.obstruct_ms);
    TEST_ASSERT_EQUAL_FLOAT(0.001f, p.adapt_rate);
    TEST_ASSERT_EQUAL_UINT32(2000, p.link_timeout_ms);
    TEST_ASSERT_EQUAL_UINT32(10000, p.relink_keep_ms);
    TEST_ASSERT_EQUAL_UINT32(300000, p.obstruct_recal_ms);
}

static void test_calib_steady_completes_at_1000(void)
{
    start();
    TEST_ASSERT_EQUAL_UINT32(1000, push_range(A, GB_MAX_SC, 0.05f, 0, 1200));
    TEST_ASSERT_EQUAL(GB_MAX_SC, B.n);
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, -50.0f, B.rssi);
}

static void test_calib_completes_only_once(void)
{
    start();
    TEST_ASSERT_EQUAL_UINT32(1000, push_range(A, GB_MAX_SC, 0.05f, 0, 1000));
    TEST_ASSERT_EQUAL_UINT32(0, push_range(A, GB_MAX_SC, 0.05f, 1000, 3000));
}

static void test_calib_mean_matches_pattern(void)
{
    float want[GB_MAX_SC];
    start();
    TEST_ASSERT_NOT_EQUAL(0, push_range(A, GB_MAX_SC, 0.05f, 0, 1000));
    gb_csi_normalize(A, want, GB_MAX_SC);
    TEST_ASSERT_LESS_THAN_FLOAT(0.01f, gb_csi_rms_dist(B.mean, want, GB_MAX_SC));
}

static void test_calib_noise_floor_and_jitter(void)
{
    start();
    TEST_ASSERT_NOT_EQUAL(0, push_range(A, GB_MAX_SC, 0.0f, 0, 1000));
    TEST_ASSERT_EQUAL_FLOAT(0.01f, B.noise);
    start();
    TEST_ASSERT_NOT_EQUAL(0, push_range(A, GB_MAX_SC, 0.2f, 0, 1000));
    TEST_ASSERT_GREATER_THAN_FLOAT(0.01f, B.noise);
}

static void test_calib_moving_then_steady(void)
{
    start();
    TEST_ASSERT_EQUAL_UINT32(0, push_range(A, GB_MAX_SC, 0.05f, 0, 500));     /* 5 steady blocks */
    TEST_ASSERT_EQUAL_UINT32(0, push_range(Bp, GB_MAX_SC, 0.05f, 500, 600));  /* someone moves */
    TEST_ASSERT_EQUAL_UINT32(1600, push_range(A, GB_MAX_SC, 0.05f, 600, 2000));
}

static void test_calib_length_change_restarts(void)
{
    start();
    TEST_ASSERT_EQUAL_UINT32(0, push_range(A, GB_MAX_SC, 0.05f, 0, 500));
    TEST_ASSERT_EQUAL_UINT32(1500, push_range(A, 52, 0.05f, 500, 2000));
    TEST_ASSERT_EQUAL(52, B.n);
}

static void test_calib_reset(void)
{
    start();
    TEST_ASSERT_EQUAL_UINT32(0, push_range(A, GB_MAX_SC, 0.05f, 0, 900));
    gb_calib_reset(&C);
    TEST_ASSERT_EQUAL_UINT32(1900, push_range(A, GB_MAX_SC, 0.05f, 900, 2500));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_params_default);
    RUN_TEST(test_calib_steady_completes_at_1000);
    RUN_TEST(test_calib_completes_only_once);
    RUN_TEST(test_calib_mean_matches_pattern);
    RUN_TEST(test_calib_noise_floor_and_jitter);
    RUN_TEST(test_calib_moving_then_steady);
    RUN_TEST(test_calib_length_change_restarts);
    RUN_TEST(test_calib_reset);
    return UNITY_END();
}
