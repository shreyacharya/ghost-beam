#include <string.h>

#include "gb/gb_frame.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_beacon_roundtrip(void)
{
    gb_beacon_t b = {0xDEADBEEF, 42}, o = {0};
    uint8_t e[GB_BEACON_LEN];
    gb_beacon_encode(&b, e);
    TEST_ASSERT_TRUE(gb_beacon_decode(e, sizeof e, &o));
    TEST_ASSERT_EQUAL_HEX32(b.seq, o.seq);
    TEST_ASSERT_EQUAL_UINT32(42, o.uptime_ms);
}

static void test_beacon_layout_little_endian(void)
{
    gb_beacon_t b = {0x04030201, 0x08070605};
    uint8_t e[GB_BEACON_LEN];
    const uint8_t want[GB_BEACON_LEN] = {'G', 'B', 'M', '1', 1, 2, 3, 4, 5, 6, 7, 8};
    gb_beacon_encode(&b, e);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(want, e, GB_BEACON_LEN);
}

static void test_beacon_rejects_bad(void)
{
    gb_beacon_t b = {7, 9}, o;
    uint8_t e[GB_BEACON_LEN];
    gb_beacon_encode(&b, e);
    TEST_ASSERT_FALSE(gb_beacon_decode(e, GB_BEACON_LEN - 1, &o));
    e[0] = 'X';
    TEST_ASSERT_FALSE(gb_beacon_decode(e, GB_BEACON_LEN, &o));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_beacon_roundtrip);
    RUN_TEST(test_beacon_layout_little_endian);
    RUN_TEST(test_beacon_rejects_bad);
    return UNITY_END();
}
