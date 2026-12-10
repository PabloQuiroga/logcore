#include "logcore/logcore.h"
#include "unity.h"

#include <stddef.h>

/* RF-016 — disabled macro must not evaluate arguments and must return OK. */

static int g_side_effect_count = 0;

static int side_effect_counter(void) {
    g_side_effect_count++;
    return g_side_effect_count;
}

static Logger *g_dummy_logger = (Logger *)(uintptr_t)0x1234;

void setUp(void) {
    g_side_effect_count = 0;
}

void tearDown(void) {
}

static void test_disabled_info_macro_does_not_evaluate_args_and_returns_ok(void) {
    /* When LOGCORE_DISABLE_INFO is defined, LOGCORE_INFO must not evaluate args. */
    LogStatus st = LOGCORE_INFO(g_dummy_logger, "n=%d", side_effect_counter());
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, st);
    TEST_ASSERT_EQUAL_INT(0, g_side_effect_count);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_disabled_info_macro_does_not_evaluate_args_and_returns_ok);
    return UNITY_END();
}
