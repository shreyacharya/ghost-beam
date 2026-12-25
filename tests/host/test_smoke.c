/* Proves the host test toolchain (gcc + CMake + Unity) works. */
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_smoke(void) { TEST_ASSERT_EQUAL_INT(1, 1); }

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_smoke);
    return UNITY_END();
}
