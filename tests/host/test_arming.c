#include "gb/gb_arming.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_arm_exit_delay_30s(void)
{
    gb_arm_t a;
    gb_arm_init(&a, false);
    TEST_ASSERT_EQUAL(GB_ARM_EV_EXIT_DELAY_STARTED, gb_arm_toggle(&a, 1000));
    TEST_ASSERT_EQUAL(GB_ARM_EV_NONE, gb_arm_tick(&a, 1000 + 29999));
    TEST_ASSERT_FALSE(gb_arm_is_armed(&a));
    TEST_ASSERT_EQUAL(GB_ARM_EV_ARMED, gb_arm_tick(&a, 1000 + 30000));
    TEST_ASSERT_TRUE(gb_arm_is_armed(&a));
    TEST_ASSERT_EQUAL(GB_ARM_EV_NONE, gb_arm_tick(&a, 1000 + 40000));
}

static void test_arm_toggle_in_exit_delay(void)
{
    gb_arm_t a;
    gb_arm_init(&a, false);
    gb_arm_toggle(&a, 0);
    TEST_ASSERT_EQUAL(GB_ARM_EV_DISARMED, gb_arm_toggle(&a, 10000));
    for (uint64_t t = 10000; t < 100000; t += 1000) TEST_ASSERT_EQUAL(GB_ARM_EV_NONE, gb_arm_tick(&a, t));
    TEST_ASSERT_EQUAL(GB_ARM_DISARMED, gb_arm_state(&a));
}

static void test_arm_start_armed(void)
{
    gb_arm_t a;
    gb_arm_init(&a, true);
    TEST_ASSERT_TRUE(gb_arm_is_armed(&a));
    TEST_ASSERT_EQUAL(GB_ARM_EV_DISARMED, gb_arm_toggle(&a, 5));
    TEST_ASSERT_FALSE(gb_arm_is_armed(&a));
}

static void test_arm_persisted(void)
{
    gb_arm_t a;
    gb_arm_init(&a, false);
    TEST_ASSERT_FALSE(gb_arm_persisted(&a));
    gb_arm_toggle(&a, 0);
    TEST_ASSERT_TRUE(gb_arm_persisted(&a)); /* exit delay counts: arming survives a reboot */
    TEST_ASSERT_FALSE(gb_arm_is_armed(&a));
    gb_arm_tick(&a, 30000);
    TEST_ASSERT_TRUE(gb_arm_persisted(&a));
    TEST_ASSERT_EQUAL_STRING("ARMED", gb_arm_event_name(GB_ARM_EV_ARMED));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_arm_exit_delay_30s);
    RUN_TEST(test_arm_toggle_in_exit_delay);
    RUN_TEST(test_arm_start_armed);
    RUN_TEST(test_arm_persisted);
    return UNITY_END();
}
