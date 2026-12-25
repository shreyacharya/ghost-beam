#include <string.h>

#include "gb/gb_policy.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static gb_policy_t P;
static gb_notice_t N;

static void test_crossing_disarmed_silent(void)
{
    gb_policy_init(&P);
    TEST_ASSERT_FALSE(gb_policy_on_event(&P, GB_EV_CROSSING, 0, false, &N));
}

static void test_crossing_rate_limit(void)
{
    gb_policy_init(&P);
    TEST_ASSERT_TRUE(gb_policy_on_event(&P, GB_EV_CROSSING, 0, true, &N));
    TEST_ASSERT_EQUAL_STRING("Doorway crossing", N.title);
    TEST_ASSERT_EQUAL_UINT8(4, N.priority);
    TEST_ASSERT_FALSE(gb_policy_on_event(&P, GB_EV_CROSSING, 29999, true, &N));
    TEST_ASSERT_TRUE(gb_policy_on_event(&P, GB_EV_CROSSING, 30000, true, &N));
}

static void test_short_link_loss_silent(void)
{
    gb_policy_init(&P);
    TEST_ASSERT_FALSE(gb_policy_on_event(&P, GB_EV_LINK_LOST, 0, true, &N));
    TEST_ASSERT_FALSE(gb_policy_tick(&P, 5000, &N));
    TEST_ASSERT_FALSE(gb_policy_on_event(&P, GB_EV_LINK_RESTORED, 9000, true, &N));
    for (uint64_t t = 9000; t < 60000; t += 500) TEST_ASSERT_FALSE(gb_policy_tick(&P, t, &N));
}

static void test_long_link_loss_lost_then_restored(void)
{
    gb_policy_init(&P);
    gb_policy_on_event(&P, GB_EV_LINK_LOST, 0, false, &N);
    TEST_ASSERT_FALSE(gb_policy_tick(&P, 9999, &N));
    TEST_ASSERT_TRUE(gb_policy_tick(&P, 10000, &N));
    TEST_ASSERT_EQUAL_STRING("Link lost", N.title);
    TEST_ASSERT_EQUAL_UINT8(5, N.priority);
    TEST_ASSERT_FALSE(gb_policy_tick(&P, 20000, &N));
    TEST_ASSERT_TRUE(gb_policy_on_event(&P, GB_EV_LINK_RESTORED, 25000, false, &N));
    TEST_ASSERT_EQUAL_STRING("Link restored", N.title);
    TEST_ASSERT_EQUAL_UINT8(3, N.priority);
}

static void test_obstruction_even_disarmed(void)
{
    gb_policy_init(&P);
    TEST_ASSERT_TRUE(gb_policy_on_event(&P, GB_EV_OBSTRUCTION, 0, false, &N));
    TEST_ASSERT_EQUAL_UINT8(4, N.priority);
    TEST_ASSERT_TRUE(gb_policy_on_event(&P, GB_EV_OBSTRUCTION_CLEARED, 1, false, &N));
    TEST_ASSERT_EQUAL_UINT8(3, N.priority);
}

static void test_recalibrating_notice_always(void)
{
    gb_policy_init(&P);
    TEST_ASSERT_TRUE(gb_policy_on_event(&P, GB_EV_RECALIBRATING, 0, false, &N));
    TEST_ASSERT_EQUAL_STRING("Doorway changed", N.title);
    TEST_ASSERT_EQUAL_STRING("Something stayed in the doorway for 5 min; learning it as the new empty doorway",
                             N.message);
    TEST_ASSERT_EQUAL_UINT8(4, N.priority);
    TEST_ASSERT_TRUE(gb_policy_on_event(&P, GB_EV_RECALIBRATING, 1, true, &N));
    TEST_ASSERT_EQUAL_STRING("Doorway changed", N.title);
}

static void test_arm_disarm_notices(void)
{
    gb_policy_init(&P);
    TEST_ASSERT_FALSE(gb_policy_on_arm(&P, GB_ARM_EV_EXIT_DELAY_STARTED, &N));
    TEST_ASSERT_TRUE(gb_policy_on_arm(&P, GB_ARM_EV_ARMED, &N));
    TEST_ASSERT_EQUAL_STRING("Armed", N.title);
    TEST_ASSERT_TRUE(gb_policy_on_arm(&P, GB_ARM_EV_DISARMED, &N));
    TEST_ASSERT_EQUAL_STRING("Disarmed", N.title);
    gb_policy_started(true, &N);
    TEST_ASSERT_EQUAL_STRING("Sensor started", N.title);
    TEST_ASSERT_EQUAL_STRING("armed", N.message);
    gb_policy_started(false, &N);
    TEST_ASSERT_EQUAL_STRING("disarmed", N.message);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crossing_disarmed_silent);
    RUN_TEST(test_crossing_rate_limit);
    RUN_TEST(test_short_link_loss_silent);
    RUN_TEST(test_long_link_loss_lost_then_restored);
    RUN_TEST(test_obstruction_even_disarmed);
    RUN_TEST(test_recalibrating_notice_always);
    RUN_TEST(test_arm_disarm_notices);
    return UNITY_END();
}
