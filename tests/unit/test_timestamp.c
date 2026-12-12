#include "internal/logcore_test_hooks.h"
#include "internal/logcore_timestamp.h"
#include "platform/logcore_platform.h"
#include "unity.h"

#include <stddef.h>
#include <string.h>

/* RF-009 (formato de salida) — soporte de timestamp UTC y abstracción de plataforma. */

void setUp(void) {
    logcore_test_reset_all();
}

void tearDown(void) {
    logcore_test_reset_all();
}

static void test_format_epoch(void) {
    LogCoreUtcTime t = {1970, 1, 1, 0, 0, 0, 0};
    char buf[25] = {0};
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_internal_timestamp_format_utc(&t, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("1970-01-01T00:00:00.000Z", buf);
}

static void test_format_pads_fields(void) {
    LogCoreUtcTime t = {2026, 3, 4, 5, 6, 7, 8};
    char buf[25] = {0};
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_internal_timestamp_format_utc(&t, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("2026-03-04T05:06:07.008Z", buf);
}

static void test_format_milliseconds_boundaries(void) {
    LogCoreUtcTime t = {2026, 12, 7, 23, 59, 59, 999};
    char buf[25] = {0};
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_internal_timestamp_format_utc(&t, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("2026-12-07T23:59:59.999Z", buf);

    t.millisecond = 1;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_internal_timestamp_format_utc(&t, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("2026-12-07T23:59:59.001Z", buf);
}

static void test_format_rejects_invalid_args(void) {
    LogCoreUtcTime t = {2026, 1, 1, 0, 0, 0, 0};
    char buf[25] = {0};
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_internal_timestamp_format_utc(NULL, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_internal_timestamp_format_utc(&t, NULL, sizeof(buf)));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_BUFFER_TOO_SMALL, logcore_internal_timestamp_format_utc(&t, buf, 24));
}

static LogCoreTestTimeResult fail_utc_now(LogCoreUtcTime *out_time, void *user_data) {
    (void)out_time;
    (void)user_data;
    return LOGCORE_TEST_TIME_FAIL;
}

static LogCoreTestTimeResult fixed_utc_now(LogCoreUtcTime *out_time, void *user_data) {
    const LogCoreUtcTime *fixed = (const LogCoreUtcTime *)user_data;
    *out_time = *fixed;
    return LOGCORE_TEST_TIME_OK;
}

static void test_platform_utc_now_failure_propagates(void) {
    LogCoreTestPlatformHooks hooks = {0};
    hooks.utc_now = fail_utc_now;
    LogCoreUtcTime out = {0};
    TEST_ASSERT_TRUE(logcore_test_set_platform_hooks(&hooks));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_PLATFORM_FAILURE, logcore_platform_utc_now(&out));
}

static void test_platform_utc_now_uses_test_hook(void) {
    LogCoreUtcTime fixed = {2030, 6, 15, 12, 30, 45, 123};
    LogCoreTestPlatformHooks hooks = {0};
    hooks.utc_now = fixed_utc_now;
    hooks.user_data = &fixed;
    LogCoreUtcTime out = {0};
    TEST_ASSERT_TRUE(logcore_test_set_platform_hooks(&hooks));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_platform_utc_now(&out));
    TEST_ASSERT_EQUAL_INT(2030, out.year);
    TEST_ASSERT_EQUAL_INT(6, out.month);
    TEST_ASSERT_EQUAL_INT(15, out.day);
    TEST_ASSERT_EQUAL_INT(12, out.hour);
    TEST_ASSERT_EQUAL_INT(30, out.minute);
    TEST_ASSERT_EQUAL_INT(45, out.second);
    TEST_ASSERT_EQUAL_INT(123, out.millisecond);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_format_epoch);
    RUN_TEST(test_format_pads_fields);
    RUN_TEST(test_format_milliseconds_boundaries);
    RUN_TEST(test_format_rejects_invalid_args);
    RUN_TEST(test_platform_utc_now_failure_propagates);
    RUN_TEST(test_platform_utc_now_uses_test_hook);
    return UNITY_END();
}
