#include "gb/gb_press.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static gb_press_fsm_t F;

static void test_idle_is_none(void)
{
    gb_press_init(&F, 3000);
    TEST_ASSERT_EQUAL(GB_PRESS_NONE, gb_press_update(&F, false, 0));
    TEST_ASSERT_EQUAL(GB_PRESS_NONE, gb_press_update(&F, false, 10000));
}

static void test_short_press_on_release(void)
{
    gb_press_init(&F, 3000);
    TEST_ASSERT_EQUAL(GB_PRESS_NONE, gb_press_update(&F, true, 1000));
    TEST_ASSERT_EQUAL(GB_PRESS_NONE, gb_press_update(&F, true, 1199));
    TEST_ASSERT_EQUAL(GB_PRESS_SHORT, gb_press_update(&F, false, 1200));
    TEST_ASSERT_EQUAL(GB_PRESS_NONE, gb_press_update(&F, false, 1300));
}

static void test_long_press_fires_once_while_held(void)
{
    gb_press_init(&F, 3000);
    TEST_ASSERT_EQUAL(GB_PRESS_NONE, gb_press_update(&F, true, 5000));
    TEST_ASSERT_EQUAL(GB_PRESS_NONE, gb_press_update(&F, true, 7999));
    TEST_ASSERT_EQUAL(GB_PRESS_LONG, gb_press_update(&F, true, 8000));
    TEST_ASSERT_EQUAL(GB_PRESS_NONE, gb_press_update(&F, true, 8500));
}

static void test_release_after_long_is_not_short(void)
{
    gb_press_init(&F, 3000);
    gb_press_update(&F, true, 0);
    TEST_ASSERT_EQUAL(GB_PRESS_LONG, gb_press_update(&F, true, 3000));
    TEST_ASSERT_EQUAL(GB_PRESS_NONE, gb_press_update(&F, false, 3600));
    TEST_ASSERT_EQUAL(GB_PRESS_NONE, gb_press_update(&F, false, 4000));
}

static void test_next_press_after_long_works(void)
{
    gb_press_init(&F, 3000);
    gb_press_update(&F, true, 0);
    gb_press_update(&F, true, 3000);
    gb_press_update(&F, false, 3500);
    TEST_ASSERT_EQUAL(GB_PRESS_NONE, gb_press_update(&F, true, 4000));
    TEST_ASSERT_EQUAL(GB_PRESS_SHORT, gb_press_update(&F, false, 4200));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_idle_is_none);
    RUN_TEST(test_short_press_on_release);
    RUN_TEST(test_long_press_fires_once_while_held);
    RUN_TEST(test_release_after_long_is_not_short);
    RUN_TEST(test_next_press_after_long_works);
    return UNITY_END();
}
