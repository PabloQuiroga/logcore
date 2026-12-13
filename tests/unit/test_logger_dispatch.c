#include "logcore/custom_sink.h"
#include "logcore/logcore.h"
#include "internal/logcore_test_hooks.h"
#include "platform/logcore_platform.h"
#include "unity.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* RF-009/RF-003/RF-005/RF-013/RF-014 — log dispatch integration (partial). */

typedef struct {
    int write_calls;
    int flush_calls;
    LogStatus write_status;
    LogStatus flush_status;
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
    }
    return s->write_status;
}

static LogStatus capture_flush(void *user_data) {
    CaptureSink *s = (CaptureSink *)user_data;
    s->flush_calls++;
    return s->flush_status;
}

static LogCoreTestTimeResult fixed_utc_now(LogCoreUtcTime *out_time, void *user_data) {
    const LogCoreUtcTime *fixed = (const LogCoreUtcTime *)user_data;
    *out_time = *fixed;
    return LOGCORE_TEST_TIME_OK;
}

static LogCoreTestTimeResult fail_utc_now(LogCoreUtcTime *out_time, void *user_data) {
    (void)out_time;
    (void)user_data;
    return LOGCORE_TEST_TIME_FAIL;
}

static void set_fixed_time(void) {
    static LogCoreUtcTime fixed = {2026, 11, 23, 8, 15, 30, 125};
    LogCoreTestPlatformHooks hooks = {0};
    hooks.utc_now = fixed_utc_now;
    hooks.user_data = &fixed;
    TEST_ASSERT_TRUE(logcore_test_set_platform_hooks(&hooks));
}

static void set_fail_time(void) {
    LogCoreTestPlatformHooks hooks = {0};
    hooks.utc_now = fail_utc_now;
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

static void test_dispatch_formats_and_writes_to_custom_sink(void) {
    set_fixed_time();
    Logger *logger = NULL;
    Sink *sink = NULL;
    CaptureSink cap = {0};
    cap.write_status = LOG_STATUS_OK;
    cap.flush_status = LOG_STATUS_OK;
    LogResult result = LOG_RESULT_NOT_EXECUTED;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_name(logger, "network"));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(capture_write, capture_flush, NULL, &cap, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(logger, LOG_LEVEL_INFO, &result, NULL, "Connection %s", "established"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_OK, result);
    TEST_ASSERT_EQUAL_INT(1, cap.write_calls);
    TEST_ASSERT_EQUAL_INT(1, cap.flush_calls);
    TEST_ASSERT_EQUAL_STRING(
        "2026-11-23T08:15:30.125Z [INFO] [network] Connection established\n",
        cap.last_record);

    destroy_logger(&logger);
}

static void test_dispatch_omits_logger_name_when_absent(void) {
    set_fixed_time();
    Logger *logger = NULL;
    Sink *sink = NULL;
    CaptureSink cap = {0};
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(capture_write, NULL, NULL, &cap, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(logger, LOG_LEVEL_WARN, &result, NULL, "hello"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_OK, result);
    TEST_ASSERT_EQUAL_STRING("2026-11-23T08:15:30.125Z [WARN] hello\n", cap.last_record);

    destroy_logger(&logger);
}

static void test_dispatch_filtered_by_sink_level_returns_filtered_without_callbacks(void) {
    set_fail_time(); /* proves timestamp not requested */
    Logger *logger = NULL;
    Sink *sink = NULL;
    CaptureSink cap = {0};
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(capture_write, capture_flush, NULL, &cap, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_set_level(sink, LOG_LEVEL_ERROR));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(logger, LOG_LEVEL_INFO, &result, NULL, "hello"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_FILTERED, result);
    TEST_ASSERT_EQUAL_INT(0, cap.write_calls);
    TEST_ASSERT_EQUAL_INT(0, cap.flush_calls);

    destroy_logger(&logger);
}

static void test_dispatch_write_failure_reports_sink_failure_and_continues(void) {
    set_fixed_time();
    Logger *logger = NULL;
    Sink *sink1 = NULL;
    Sink *sink2 = NULL;
    CaptureSink cap1 = {0};
    CaptureSink cap2 = {0};
    cap1.write_status = LOG_STATUS_PLATFORM_FAILURE;
    cap2.write_status = LOG_STATUS_OK;
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    LogSinkError errors[4];
    LogDiagnostic diag = {errors, 4, 0, 0, false};

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(capture_write, capture_flush, NULL, &cap1, &sink1));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(capture_write, capture_flush, NULL, &cap2, &sink2));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink1));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink2));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(logger, LOG_LEVEL_INFO, &result, &diag, "hello"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_SINK_FAILURE, result);
    TEST_ASSERT_EQUAL_INT(1, cap1.write_calls);
    TEST_ASSERT_EQUAL_INT(0, cap1.flush_calls); /* no flush after failed write */
    TEST_ASSERT_EQUAL_INT(1, cap2.write_calls);
    TEST_ASSERT_EQUAL_INT(1, cap2.flush_calls);
    TEST_ASSERT_EQUAL_UINT(1U, (unsigned int)diag.sink_errors_count);
    TEST_ASSERT_EQUAL_INT(LOG_SINK_ERROR_WRITE, diag.sink_errors[0].error_type);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_PLATFORM_FAILURE, diag.sink_errors[0].callback_status);

    destroy_logger(&logger);
}

static void test_dispatch_flush_failure_reports_sink_failure(void) {
    set_fixed_time();
    Logger *logger = NULL;
    Sink *sink = NULL;
    CaptureSink cap = {0};
    cap.write_status = LOG_STATUS_OK;
    cap.flush_status = LOG_STATUS_PLATFORM_FAILURE;
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    LogSinkError errors[2];
    LogDiagnostic diag = {errors, 2, 0, 0, false};

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(capture_write, capture_flush, NULL, &cap, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(logger, LOG_LEVEL_INFO, &result, &diag, "hello"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_SINK_FAILURE, result);
    TEST_ASSERT_EQUAL_INT(1, cap.write_calls);
    TEST_ASSERT_EQUAL_INT(1, cap.flush_calls);
    TEST_ASSERT_EQUAL_UINT(1U, (unsigned int)diag.sink_errors_count);
    TEST_ASSERT_EQUAL_INT(LOG_SINK_ERROR_FLUSH, diag.sink_errors[0].error_type);

    destroy_logger(&logger);
}

static void test_dispatch_timestamp_failure_returns_platform_failure_no_write(void) {
    set_fail_time();
    Logger *logger = NULL;
    Sink *sink = NULL;
    CaptureSink cap = {0};
    LogResult result = LOG_RESULT_NOT_EXECUTED;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(capture_write, capture_flush, NULL, &cap, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_PLATFORM_FAILURE,
                          logcore_logger_log(logger, LOG_LEVEL_INFO, &result, NULL, "hello"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_PLATFORM_FAILURE, result);
    TEST_ASSERT_EQUAL_INT(0, cap.write_calls);

    destroy_logger(&logger);
}

static void test_dispatch_logger_level_filters_before_timestamp(void) {
    set_fail_time(); /* proves timestamp not requested */
    Logger *logger = NULL;
    Sink *sink = NULL;
    CaptureSink cap = {0};
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_level(logger, LOG_LEVEL_ERROR));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(capture_write, capture_flush, NULL, &cap, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(logger, LOG_LEVEL_INFO, &result, NULL, "hello"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_FILTERED, result);
    TEST_ASSERT_EQUAL_INT(0, cap.write_calls);

    destroy_logger(&logger);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_dispatch_formats_and_writes_to_custom_sink);
    RUN_TEST(test_dispatch_omits_logger_name_when_absent);
    RUN_TEST(test_dispatch_filtered_by_sink_level_returns_filtered_without_callbacks);
    RUN_TEST(test_dispatch_write_failure_reports_sink_failure_and_continues);
    RUN_TEST(test_dispatch_flush_failure_reports_sink_failure);
    RUN_TEST(test_dispatch_timestamp_failure_returns_platform_failure_no_write);
    RUN_TEST(test_dispatch_logger_level_filters_before_timestamp);
    return UNITY_END();
}
