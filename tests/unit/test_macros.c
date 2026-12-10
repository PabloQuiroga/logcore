#include "logcore/custom_sink.h"
#include "logcore/logcore.h"
#include "internal/logcore_test_hooks.h"
#include "unity.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* RF-016 — convenience macros. */

typedef struct {
    int write_calls;
    char last_record[256];
    size_t last_record_size;
} CaptureSink;

static LogStatus capture_write(void *user_data, const char *record, size_t record_size) {
    CaptureSink *s = (CaptureSink *)user_data;
    s->write_calls++;
    s->last_record_size = record_size;
    if (record_size < sizeof(s->last_record)) {
        memcpy(s->last_record, record, record_size);
        s->last_record[record_size] = '\0';
    } else {
        s->last_record[0] = '\0';
    }
    return LOG_STATUS_OK;
}

static LogCoreTestTimeResult fixed_utc_now(LogCoreUtcTime *out_time, void *user_data) {
    const LogCoreUtcTime *fixed = (const LogCoreUtcTime *)user_data;
    *out_time = *fixed;
    return LOGCORE_TEST_TIME_OK;
}

static void set_fixed_time(void) {
    static LogCoreUtcTime fixed = {2026, 11, 23, 8, 15, 30, 125};
    LogCoreTestPlatformHooks hooks = {0};
    hooks.utc_now = fixed_utc_now;
    hooks.user_data = &fixed;
    TEST_ASSERT_TRUE(logcore_test_set_platform_hooks(&hooks));
}

void setUp(void) {
    logcore_test_reset_all();
}

void tearDown(void) {
    logcore_test_reset_all();
}

static void destroy_logger(Logger **logger) {
    if (logger != NULL && *logger != NULL) {
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(logger));
    }
}

static const char *last_level_token(const char *record) {
    const char *open = strchr(record, '[');
    return open;
}

static void test_macro_info_dispatches_level_and_returns_ok(void) {
    set_fixed_time();
    Logger *logger = NULL;
    Sink *sink = NULL;
    CaptureSink cap = {0};

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(capture_write, NULL, NULL, &cap, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));

    LogStatus st = LOGCORE_INFO(logger, "hello %s", "world");
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, st);
    TEST_ASSERT_EQUAL_INT(1, cap.write_calls);

    const char *tok = last_level_token(cap.last_record);
    TEST_ASSERT_NOT_NULL(tok);
    TEST_ASSERT_TRUE(strncmp(tok, "[INFO]", 6) == 0);

    destroy_logger(&logger);
}

static int g_side_effect_count = 0;

static int side_effect_counter(void) {
    g_side_effect_count++;
    return g_side_effect_count;
}

static void test_macro_evaluates_args_once_when_enabled(void) {
    set_fixed_time();
    Logger *logger = NULL;
    Sink *sink = NULL;
    CaptureSink cap = {0};
    g_side_effect_count = 0;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(capture_write, NULL, NULL, &cap, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));

    LogStatus st = LOGCORE_INFO(logger, "n=%d", side_effect_counter());
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, st);
    /* argument evaluated exactly once */
    TEST_ASSERT_EQUAL_INT(1, g_side_effect_count);
    TEST_ASSERT_EQUAL_INT(1, cap.write_calls);
    TEST_ASSERT_NOT_NULL(strstr(cap.last_record, "n=1"));

    destroy_logger(&logger);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_macro_info_dispatches_level_and_returns_ok);
    RUN_TEST(test_macro_evaluates_args_once_when_enabled);
    return UNITY_END();
}
