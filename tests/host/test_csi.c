#include <math.h>

#include "gb/gb_csi.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_amplitudes_pairs(void)
{
    const int8_t r[] = {3, 4, 0, -5};
    float o[4];
    TEST_ASSERT_EQUAL(2, gb_csi_amplitudes(r, 4, o, 4));
    TEST_ASSERT_EQUAL_FLOAT(5.0f, o[0]);
    TEST_ASSERT_EQUAL_FLOAT(5.0f, o[1]);
}

static void test_amplitudes_ignores_odd_byte(void)
{
    const int8_t r[] = {3, 4, 7};
    float o[2];
    TEST_ASSERT_EQUAL(1, gb_csi_amplitudes(r, 3, o, 2));
    TEST_ASSERT_EQUAL(0, gb_csi_amplitudes(r, 0, o, 2));
}

static void test_amplitudes_extreme_values(void)
{
    const int8_t r[] = {-128, -128};
    float o[1];
    TEST_ASSERT_EQUAL(1, gb_csi_amplitudes(r, 2, o, 1));
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, 181.019f, o[0]);
}

static void test_amplitudes_caps_at_max(void)
{
    int8_t r[200];
    float o[GB_MAX_SC + 1];
    for (int i = 0; i < 200; i++) r[i] = 1;
    o[GB_MAX_SC] = -99.0f;
    TEST_ASSERT_EQUAL(GB_MAX_SC, gb_csi_amplitudes(r, sizeof r, o, GB_MAX_SC));
    TEST_ASSERT_EQUAL_FLOAT(-99.0f, o[GB_MAX_SC]);
}

static void test_normalize_mean_one(void)
{
    float v[3] = {2, 4, 6};
    gb_csi_normalize(v, v, 3); /* in == out */
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 1.0f, (v[0] + v[1] + v[2]) / 3.0f);
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.5f, v[0]);
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 1.5f, v[2]);
}

static void test_normalize_all_zero(void)
{
    const float in[4] = {0, 0, 0, 0};
    float out[4] = {9, 9, 9, 9};
    gb_csi_normalize(in, out, 4);
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_FALSE(isnan(out[i]));
        TEST_ASSERT_EQUAL_FLOAT(0.0f, out[i]);
    }
}

static void test_normalize_n_zero(void)
{
    float v[1] = {5};
    gb_csi_normalize(v, v, 0);
    TEST_ASSERT_EQUAL_FLOAT(5.0f, v[0]); /* nothing touched */
}

static void test_rms_dist(void)
{
    const float a[2] = {1, 1}, b[2] = {2, 0};
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 1.0f, gb_csi_rms_dist(a, b, 2));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, gb_csi_rms_dist(a, b, 0));
}

static void test_select_keeps_51(void)
{
    float in[64], out[GB_SELECTED_SC];
    for (int i = 0; i < 64; i++) in[i] = (float)i;
    TEST_ASSERT_EQUAL(GB_SELECTED_SC, gb_csi_select(in, 64, out));
    TEST_ASSERT_EQUAL_FLOAT(2.0f, out[0]);
    TEST_ASSERT_EQUAL_FLOAT(26.0f, out[24]);
    TEST_ASSERT_EQUAL_FLOAT(38.0f, out[25]);
    TEST_ASSERT_EQUAL_FLOAT(63.0f, out[50]);
}

static void test_select_rejects_other_lengths(void)
{
    float in[128] = {0}, out[GB_SELECTED_SC];
    TEST_ASSERT_EQUAL(0, gb_csi_select(in, 63, out));
    TEST_ASSERT_EQUAL(0, gb_csi_select(in, 128, out));
    TEST_ASSERT_EQUAL(0, gb_csi_select(in, 0, out));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_amplitudes_pairs);
    RUN_TEST(test_amplitudes_ignores_odd_byte);
    RUN_TEST(test_amplitudes_extreme_values);
    RUN_TEST(test_amplitudes_caps_at_max);
    RUN_TEST(test_normalize_mean_one);
    RUN_TEST(test_normalize_all_zero);
    RUN_TEST(test_normalize_n_zero);
    RUN_TEST(test_rms_dist);
    RUN_TEST(test_select_keeps_51);
    RUN_TEST(test_select_rejects_other_lengths);
    return UNITY_END();
}
