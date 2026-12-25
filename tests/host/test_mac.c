#include <string.h>

#include "gb/gb_mac.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static const char *const BAD[] = {
    "",
    "aa:bb:cc:dd:ee:f",   /* 16 chars */
    "aa:bb:cc:dd:ee:fff", /* 18 chars */
    "aa-bb-cc-dd-ee-ff",
    "aa:bb:cc:dd:ee-ff",
    "ag:bb:cc:dd:ee:ff",
    "aa:bb:cc:dd:ee:fg",
    "aa:bb:cc:dd:ee:ff ",
    " a:bb:cc:dd:ee:ff",
};

static void test_parse_mac_lower_and_upper(void)
{
    static const uint8_t want[6] = {0x0a, 0x1b, 0x9c, 0xd0, 0xef, 0xff};
    uint8_t out[6] = {0};
    TEST_ASSERT_TRUE(gb_parse_mac("0a:1b:9c:d0:ef:ff", out));
    for (int i = 0; i < 6; i++) TEST_ASSERT_EQUAL_HEX8(want[i], out[i]);
    memset(out, 0, sizeof out);
    TEST_ASSERT_TRUE(gb_parse_mac("0A:1B:9C:D0:EF:FF", out));
    for (int i = 0; i < 6; i++) TEST_ASSERT_EQUAL_HEX8(want[i], out[i]);
}

static void test_parse_mac_rejects_bad(void)
{
    uint8_t out[6];
    TEST_ASSERT_FALSE(gb_parse_mac(NULL, out));
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        TEST_ASSERT_FALSE_MESSAGE(gb_parse_mac(BAD[i], out), BAD[i]);
    }
}

static void test_parse_mac_leaves_out_on_failure(void)
{
    uint8_t out[6], before[6];
    memset(before, 0x5a, sizeof before);
    memcpy(out, before, sizeof out);
    TEST_ASSERT_FALSE(gb_parse_mac(NULL, out));
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) gb_parse_mac(BAD[i], out);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(before, out, sizeof out);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parse_mac_lower_and_upper);
    RUN_TEST(test_parse_mac_rejects_bad);
    RUN_TEST(test_parse_mac_leaves_out_on_failure);
    return UNITY_END();
}
