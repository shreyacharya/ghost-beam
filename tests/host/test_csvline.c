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

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_csv_line_format);
    return UNITY_END();
}
