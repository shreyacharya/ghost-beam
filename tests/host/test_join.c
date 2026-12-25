#include "gb/gb_join.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static gb_join_t J;
static unsigned T;

static void test_first_fails_retry_fast_five_times(void)
{
    gb_join_init(&J);
    for (unsigned i = 1; i <= GB_JOIN_FAST_TRIES; i++) {
        TEST_ASSERT_EQUAL_UINT32(GB_JOIN_FAST_GAP_MS, gb_join_on_fail(&J, false, &T));
        TEST_ASSERT_EQUAL_UINT(i, T);
    }
    TEST_ASSERT_EQUAL_UINT32(30000, gb_join_on_fail(&J, false, &T));
    TEST_ASSERT_EQUAL_UINT(0, T);
}

static void test_back_off_30_60_120_then_300(void)
{
    gb_join_init(&J);
    for (unsigned i = 0; i < GB_JOIN_FAST_TRIES; i++) gb_join_on_fail(&J, false, &T);
    TEST_ASSERT_EQUAL_UINT32(30000, gb_join_on_fail(&J, false, &T));
    TEST_ASSERT_EQUAL_UINT32(60000, gb_join_on_fail(&J, false, &T));
    TEST_ASSERT_EQUAL_UINT32(120000, gb_join_on_fail(&J, false, &T));
    TEST_ASSERT_EQUAL_UINT32(300000, gb_join_on_fail(&J, false, &T));
    TEST_ASSERT_EQUAL_UINT32(300000, gb_join_on_fail(&J, false, &T));
    TEST_ASSERT_EQUAL_UINT(0, T);
}

static void test_losing_a_joined_link_backs_off_without_fast_retries(void)
{
    gb_join_init(&J);
    gb_join_on_ip(&J);
    TEST_ASSERT_EQUAL_UINT32(30000, gb_join_on_fail(&J, true, &T));
    TEST_ASSERT_EQUAL_UINT(0, T);
}

static void test_ip_resets_fast_budget_and_back_off(void)
{
    gb_join_init(&J);
    for (unsigned i = 0; i < GB_JOIN_FAST_TRIES + 3; i++) gb_join_on_fail(&J, false, &T);
    gb_join_on_ip(&J);
    TEST_ASSERT_EQUAL_UINT32(30000, gb_join_on_fail(&J, true, &T));   /* lost */
    TEST_ASSERT_EQUAL_UINT32(GB_JOIN_FAST_GAP_MS, gb_join_on_fail(&J, false, &T)); /* rejoin refused */
    TEST_ASSERT_EQUAL_UINT(1, T);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_first_fails_retry_fast_five_times);
    RUN_TEST(test_back_off_30_60_120_then_300);
    RUN_TEST(test_losing_a_joined_link_backs_off_without_fast_retries);
    RUN_TEST(test_ip_resets_fast_budget_and_back_off);
    return UNITY_END();
}
