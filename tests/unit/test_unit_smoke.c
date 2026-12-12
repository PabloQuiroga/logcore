#include "unity.h"

/* TRACEABILITY: exempt - infrastructure-only smoke test; does not verify any RF/RNF. */

void setUp(void) {
}

void tearDown(void) {
}

static void test_unity_and_ctest_are_wired(void) {
    TEST_ASSERT_EQUAL_INT(0, 0);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_unity_and_ctest_are_wired);
    return UNITY_END();
}
