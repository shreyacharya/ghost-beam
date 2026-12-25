#include <stdio.h>
#include <string.h>

#include "gb/gb_csvline.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_csv_line_format(void)
{
    gb_params_t p = gb_params_default();
    static gb_det_t d;
    gb_meas_t m = {.t_ms = 1234, .seq = 77, .rssi = -48, .n = 0};
    char buf[128];
    gb_det_init(&d, &p);
    int len = gb_csv_line(buf, sizeof buf, &m, &d, true);
    TEST_ASSERT_EQUAL_INT((int)strlen(buf), len);
    TEST_ASSERT_EQUAL_STRING("CSV,det,1234,77,-48,0.00,0.0,CALIBRATING,1", buf);
    int fields = 1;
    for (const char *c = buf; *c; c++) fields += (*c == ',');
    TEST_ASSERT_EQUAL_INT(9, fields);

    char small[8];
    memset(small, 'X', sizeof small);
    len = gb_csv_line(small, sizeof small, &m, &d, false);
    TEST_ASSERT_EQUAL_INT(7, len);
    TEST_ASSERT_EQUAL_STRING("CSV,det", small);
    TEST_ASSERT_EQUAL_INT(0, gb_csv_line(small, 0, &m, &d, false));
}

static void test_csv_parse_raw(void)
{
    char line[1024];
    size_t pos = (size_t)snprintf(line, sizeof line, "12.345,CSV,raw,987654,4321,-61");
    for (int i = 0; i < 64; i++) {
        const int n = snprintf(line + pos, sizeof line - pos, ",%d.5", i);
        TEST_ASSERT_TRUE(n > 0 && (size_t)n < sizeof line - pos); /* never step past the buffer */
        pos += (size_t)n;
    }
    gb_meas_t m;
    TEST_ASSERT_TRUE(gb_csv_parse_raw(line, &m));
    TEST_ASSERT_EQUAL_UINT64(987654, m.t_ms);
    TEST_ASSERT_EQUAL_UINT32(4321, m.seq);
    TEST_ASSERT_EQUAL_INT8(-61, m.rssi);
    TEST_ASSERT_EQUAL(64, m.n);
    TEST_ASSERT_EQUAL_FLOAT(0.5f, m.amps[0]);
    TEST_ASSERT_EQUAL_FLOAT(63.5f, m.amps[63]);
}

static void test_csv_parse_rejects_other_lines(void)
{
    gb_meas_t m;
    TEST_ASSERT_FALSE(gb_csv_parse_raw("CSV,det,1,2,-50,0.00,0.0,IDLE,0", &m));
    TEST_ASSERT_FALSE(gb_csv_parse_raw("I (123) gb: link: frames/s=100", &m));
    TEST_ASSERT_FALSE(gb_csv_parse_raw("CSV,raw,1,2,-50", &m));      /* no amplitudes */
    TEST_ASSERT_FALSE(gb_csv_parse_raw("CSV,raw,1,2", &m));          /* cut short */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_csv_line_format);
    RUN_TEST(test_csv_parse_raw);
    RUN_TEST(test_csv_parse_rejects_other_lines);
    return UNITY_END();
}
