#include <stdint.h>
#include <string.h>

#include "gb/gb_detector.h"
#include "test_support.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static gb_params_t P;
static gb_det_t D;
static gb_meas_t M;
static float A[GB_MAX_SC], Bp[GB_MAX_SC];
static uint32_t K; /* frame counter: t_ms = 10 * K, seq = K */

static gb_event_t feed(const float *base)
{
    make_frame(base, GB_MAX_SC, 0.05f, K, M.amps);
    M.n = GB_MAX_SC;
    M.seq = K;
    M.t_ms = 10ull * K;
    M.rssi = -50;
    K++;
    return gb_det_on_frame(&D, &M);
}

/* Feed n frames, count each event type. */
static void run(const float *base, uint32_t n, int counts[7])
{
    for (uint32_t i = 0; i < n; i++) counts[feed(base)]++;
}

static void start(void)
{
    P = gb_params_default();
    gb_det_init(&D, &P);
    pattern_a(A, GB_MAX_SC);
    pattern_b(Bp, GB_MAX_SC);
    K = 0;
}

static void calibrate(void)
{
    start();
    int c[7] = {0};
    run(A, 1000, c);
    TEST_ASSERT_EQUAL_INT(1, c[GB_EV_CALIBRATION_DONE]);
    TEST_ASSERT_EQUAL(GB_ST_IDLE, gb_det_state(&D));
}

static void test_crossing_once_per_walkthrough(void)
{
    int c[7] = {0};
    calibrate();
    run(A, 200, c);
    run(Bp, 30, c);
    run(A, 300, c);
    TEST_ASSERT_EQUAL_INT(1, c[GB_EV_CROSSING]);
    TEST_ASSERT_EQUAL_INT(530 - 1, c[GB_EV_NONE]);
    TEST_ASSERT_EQUAL(GB_ST_IDLE, gb_det_state(&D));
}

static void test_no_event_empty_hour(void)
{
    int c[7] = {0};
    calibrate();
    run(A, 360000, c);
    TEST_ASSERT_EQUAL_INT(360000, c[GB_EV_NONE]);
}

static void test_two_crossings_in_cooldown_one_event(void)
{
    int c[7] = {0};
    calibrate();
    run(Bp, 30, c);
    run(A, 50, c); /* 0.5 s later, still inside the 2 s cooldown */
    run(Bp, 30, c);
    run(A, 300, c);
    TEST_ASSERT_EQUAL_INT(1, c[GB_EV_CROSSING]);
}

static void test_second_crossing_after_cooldown(void)
{
    int c[7] = {0};
    calibrate();
    run(Bp, 30, c);
    run(A, 300, c); /* 3 s */
    run(Bp, 30, c);
    run(A, 100, c);
    TEST_ASSERT_EQUAL_INT(2, c[GB_EV_CROSSING]);
}

static void test_obstruction_30s_no_adapt(void)
{
    int c[7] = {0};
    float before[GB_MAX_SC];
    calibrate();
    memcpy(before, D.base.mean, sizeof before);
    run(Bp, 3100, c); /* 31 s in the beam */
    TEST_ASSERT_EQUAL_INT(1, c[GB_EV_CROSSING]);
    TEST_ASSERT_EQUAL_INT(1, c[GB_EV_OBSTRUCTION]);
    TEST_ASSERT_EQUAL(GB_ST_OBSTRUCTED, gb_det_state(&D));
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(before, D.base.mean, GB_MAX_SC);
    run(A, 50, c);
    TEST_ASSERT_EQUAL_INT(1, c[GB_EV_OBSTRUCTION_CLEARED]);
    TEST_ASSERT_EQUAL(GB_ST_IDLE, gb_det_state(&D));
}

static void test_link_lost_once_restored_recalibrates(void)
{
    calibrate();
    const uint64_t last = M.t_ms;
    TEST_ASSERT_EQUAL(GB_EV_NONE, gb_det_tick(&D, last + 2000));
    TEST_ASSERT_EQUAL(GB_EV_LINK_LOST, gb_det_tick(&D, last + 2001));
    TEST_ASSERT_EQUAL(GB_ST_LINK_DOWN, gb_det_state(&D));
    TEST_ASSERT_EQUAL(GB_EV_NONE, gb_det_tick(&D, last + 5000));
    K += 500;
    TEST_ASSERT_EQUAL(GB_EV_LINK_RESTORED, feed(A));
    TEST_ASSERT_EQUAL(GB_ST_CALIBRATING, gb_det_state(&D));
}

static void meas_seq(uint32_t seq)
{
    memset(&M, 0, sizeof M);
    pattern_a(M.amps, GB_MAX_SC);
    M.n = GB_MAX_SC;
    M.seq = seq;
    gb_det_on_frame(&D, &M);
}

static void test_seq_gaps(void)
{
    start();
    meas_seq(1);
    meas_seq(2);
    meas_seq(5);
    TEST_ASSERT_EQUAL_UINT64(2, gb_det_stats(&D).gaps);
    TEST_ASSERT_EQUAL_UINT64(3, gb_det_stats(&D).frames);
}

static void test_seq_reset_not_gap(void)
{
    start();
    meas_seq(1000);
    meas_seq(0);
    TEST_ASSERT_EQUAL_UINT64(0, gb_det_stats(&D).gaps);
    TEST_ASSERT_EQUAL_UINT32(1, gb_det_stats(&D).resets);
    start(); /* wrap: UINT32_MAX then 0 is a reset, never ~4e9 gaps */
    meas_seq(UINT32_MAX);
    meas_seq(0);
    TEST_ASSERT_EQUAL_UINT64(0, gb_det_stats(&D).gaps);
    TEST_ASSERT_EQUAL_UINT32(1, gb_det_stats(&D).resets);
}

static void test_zero_frame_ignored(void)
{
    calibrate();
    const float score = gb_det_score(&D);
    const uint64_t frames = gb_det_stats(&D).frames;
    memset(M.amps, 0, sizeof M.amps);
    M.seq = K++;
    TEST_ASSERT_EQUAL(GB_EV_NONE, gb_det_on_frame(&D, &M));
    M.n = 0;
    M.seq = K++;
    TEST_ASSERT_EQUAL(GB_EV_NONE, gb_det_on_frame(&D, &M));
    TEST_ASSERT_EQUAL_FLOAT(score, gb_det_score(&D));
    TEST_ASSERT_EQUAL_UINT64(frames + 2, gb_det_stats(&D).frames);
    TEST_ASSERT_EQUAL(GB_ST_IDLE, gb_det_state(&D));
}

static void test_names(void)
{
    TEST_ASSERT_EQUAL_STRING("CROSSING", gb_event_name(GB_EV_CROSSING));
    TEST_ASSERT_EQUAL_STRING("LINK_LOST", gb_event_name(GB_EV_LINK_LOST));
    TEST_ASSERT_EQUAL_STRING("CALIBRATING", gb_state_name(GB_ST_CALIBRATING));
    TEST_ASSERT_EQUAL_STRING("OBSTRUCTED", gb_state_name(GB_ST_OBSTRUCTED));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crossing_once_per_walkthrough);
    RUN_TEST(test_no_event_empty_hour);
    RUN_TEST(test_two_crossings_in_cooldown_one_event);
    RUN_TEST(test_second_crossing_after_cooldown);
    RUN_TEST(test_obstruction_30s_no_adapt);
    RUN_TEST(test_link_lost_once_restored_recalibrates);
    RUN_TEST(test_seq_gaps);
    RUN_TEST(test_seq_reset_not_gap);
    RUN_TEST(test_zero_frame_ignored);
    RUN_TEST(test_names);
    return UNITY_END();
}
