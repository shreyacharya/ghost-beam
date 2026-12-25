#include "gb/gb_chan.h"
#include "gb/gb_policy.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static gb_chan_t C;
static bool F;

static void test_stays_while_acked_or_few_fails(void)
{
    gb_chan_init(&C, 6);
    for (int i = 0; i < 100; i++) TEST_ASSERT_EQUAL_UINT8(6, gb_chan_on_result(&C, true, &F));
    for (int i = 0; i < 19; i++) TEST_ASSERT_EQUAL_UINT8(6, gb_chan_on_result(&C, false, &F));
    TEST_ASSERT_EQUAL_UINT8(6, gb_chan_on_result(&C, true, &F)); /* an ACK resets the count */
    for (int i = 0; i < 19; i++) TEST_ASSERT_EQUAL_UINT8(6, gb_chan_on_result(&C, false, &F));
    TEST_ASSERT_FALSE(F);
}

static void test_twenty_fails_start_search_at_1(void)
{
    gb_chan_init(&C, 6);
    for (int i = 0; i < 19; i++) gb_chan_on_result(&C, false, &F);
    TEST_ASSERT_EQUAL_UINT8(1, gb_chan_on_result(&C, false, &F));
    TEST_ASSERT_EQUAL_UINT8(2, gb_chan_on_result(&C, false, &F));
    TEST_ASSERT_EQUAL_UINT8(3, gb_chan_on_result(&C, false, &F));
    TEST_ASSERT_FALSE(F);
}

static void test_stays_on_first_acked(void)
{
    gb_chan_init(&C, 6);
    for (int i = 0; i < 20; i++) gb_chan_on_result(&C, false, &F);      /* next: 1 */
    for (int ch = 1; ch < 11; ch++) gb_chan_on_result(&C, false, &F);   /* 1..10 fail, next: 11 */
    TEST_ASSERT_EQUAL_UINT8(11, C.channel);
    TEST_ASSERT_EQUAL_UINT8(11, gb_chan_on_result(&C, true, &F));
    TEST_ASSERT_TRUE(F);
    TEST_ASSERT_EQUAL_UINT8(11, gb_chan_on_result(&C, true, &F));
    TEST_ASSERT_FALSE(F);
}

static void test_search_wraps_13_to_1(void)
{
    gb_chan_init(&C, 6);
    for (int i = 0; i < 20; i++) gb_chan_on_result(&C, false, &F);
    for (int ch = 1; ch <= 13; ch++) gb_chan_on_result(&C, false, &F);
    TEST_ASSERT_EQUAL_UINT8(1, C.channel);
    TEST_ASSERT_TRUE(C.searching);
}

static void test_ntfy_url(void)
{
    char b[40];
    TEST_ASSERT_TRUE(gb_ntfy_url(b, sizeof b, "https://ntfy.sh", "abc"));
    TEST_ASSERT_EQUAL_STRING("https://ntfy.sh/abc", b);
    TEST_ASSERT_TRUE(gb_ntfy_url(b, sizeof b, "http://10.0.0.2:8080/", "abc"));
    TEST_ASSERT_EQUAL_STRING("http://10.0.0.2:8080/abc", b);
    TEST_ASSERT_FALSE(gb_ntfy_url(b, sizeof b, "", "abc"));
    TEST_ASSERT_FALSE(gb_ntfy_url(b, sizeof b, "https://ntfy.sh", ""));
    TEST_ASSERT_FALSE(gb_ntfy_url(b, 10, "https://ntfy.sh", "abc"));
    TEST_ASSERT_EQUAL_STRING("", b);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_stays_while_acked_or_few_fails);
    RUN_TEST(test_twenty_fails_start_search_at_1);
    RUN_TEST(test_stays_on_first_acked);
    RUN_TEST(test_search_wraps_13_to_1);
    RUN_TEST(test_ntfy_url);
    return UNITY_END();
}
