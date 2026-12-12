#include "logcore/logcore.h"
#include "unity.h"

#include <stddef.h>
#include <stdint.h>

/* RF-003 — logging validation and filtering (early pipeline). */

void setUp(void) {
}

void tearDown(void) {
}

static void destroy_logger(Logger **logger) {
    if (logger != NULL && *logger != NULL) {
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(logger));
    }
}

static void test_log_rejects_null_out_result(void) {
    Logger *logger = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT,
                          logcore_logger_log(logger, LOG_LEVEL_INFO, NULL, NULL, "hello"));

    destroy_logger(&logger);
}

static void test_log_initializes_out_result_before_argument_validation(void) {
    LogResult result = (LogResult)999;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT,
                          logcore_logger_log(NULL, LOG_LEVEL_INFO, &result, NULL, "hello"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_NOT_EXECUTED, result);
}

static void test_log_invalid_format_preserves_not_executed_result(void) {
    Logger *logger = NULL;
    LogResult result = (LogResult)999;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT,
                          logcore_logger_log(logger, LOG_LEVEL_INFO, &result, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_NOT_EXECUTED, result);

    destroy_logger(&logger);
}

static void test_log_invalid_level_preserves_not_executed_result(void) {
    Logger *logger = NULL;
    LogResult result = (LogResult)999;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT,
                          logcore_logger_log(logger, (LogLevel)99, &result, NULL, "hello"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_NOT_EXECUTED, result);

    destroy_logger(&logger);
}

static void test_log_initializes_coherent_diagnostic_before_other_validations(void) {
    LogSinkError errors[2];
    errors[0].sink_id = 11;
    errors[0].error_type = (LogSinkErrorType)77;
    errors[0].platform_error_code = 55;
    errors[0].callback_status = (LogStatus)88;
    errors[1] = errors[0];
    LogDiagnostic diagnostic;
    diagnostic.sink_errors = errors;
    diagnostic.sink_errors_capacity = 2;
    diagnostic.sink_errors_count = 9;
    diagnostic.sink_errors_total = 9;
    diagnostic.sink_errors_truncated = true;

    LogResult result = (LogResult)999;
    /* logger NULL => invalid arg, but diagnostic was coherent so it must be initialized */
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT,
                          logcore_logger_log(NULL, LOG_LEVEL_INFO, &result, &diagnostic, "hello"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_NOT_EXECUTED, result);
    TEST_ASSERT_EQUAL_UINT(0U, (unsigned int)diagnostic.sink_errors_count);
    TEST_ASSERT_EQUAL_UINT(0U, (unsigned int)diagnostic.sink_errors_total);
    TEST_ASSERT_FALSE(diagnostic.sink_errors_truncated);
    /* buffer content must not be written */
    TEST_ASSERT_EQUAL_UINT64((uint64_t)11, (uint64_t)errors[0].sink_id);
}

static void test_log_rejects_incoherent_diagnostic_without_modifying_it(void) {
    LogDiagnostic diagnostic;
    diagnostic.sink_errors = NULL;
    diagnostic.sink_errors_capacity = 2;
    diagnostic.sink_errors_count = 7;
    diagnostic.sink_errors_total = 8;
    diagnostic.sink_errors_truncated = true;

    LogResult result = (LogResult)999;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT,
                          logcore_logger_log(NULL, LOG_LEVEL_INFO, &result, &diagnostic, "hello"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_NOT_EXECUTED, result);
    TEST_ASSERT_EQUAL_UINT(7U, (unsigned int)diagnostic.sink_errors_count);
    TEST_ASSERT_EQUAL_UINT(8U, (unsigned int)diagnostic.sink_errors_total);
    TEST_ASSERT_TRUE(diagnostic.sink_errors_truncated);
}

static void test_log_no_sinks_returns_no_sinks(void) {
    Logger *logger = NULL;
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(logger, LOG_LEVEL_INFO, &result, NULL, "hello"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_NO_SINKS, result);

    destroy_logger(&logger);
}

static void test_log_no_sinks_takes_precedence_over_logger_level_filter(void) {
    Logger *logger = NULL;
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    /* Message would be filtered by level, but step 9 (no sinks) happens before step 10. */
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_level(logger, LOG_LEVEL_ERROR));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(logger, LOG_LEVEL_INFO, &result, NULL, "hello"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_NO_SINKS, result);

    destroy_logger(&logger);
}

static void test_log_invalid_format_wins_over_no_sinks_and_filter(void) {
    Logger *logger = NULL;
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    /* Would be filtered by level, and logger has no sinks — but format is invalid. */
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_level(logger, LOG_LEVEL_ERROR));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(logger, LOG_LEVEL_INFO, &result, NULL, "%"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_INVALID_FORMAT, result);

    destroy_logger(&logger);
}

static void test_log_simple_returns_status_for_invalid_args(void) {
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT,
                          logcore_logger_log_simple(NULL, LOG_LEVEL_INFO, "hello"));
}

static void test_log_simple_returns_ok_for_filtered_message(void) {
    Logger *logger = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_level(logger, LOG_LEVEL_ERROR));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log_simple(logger, LOG_LEVEL_INFO, "hello"));

    destroy_logger(&logger);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_log_rejects_null_out_result);
    RUN_TEST(test_log_initializes_out_result_before_argument_validation);
    RUN_TEST(test_log_invalid_format_preserves_not_executed_result);
    RUN_TEST(test_log_invalid_level_preserves_not_executed_result);
    RUN_TEST(test_log_initializes_coherent_diagnostic_before_other_validations);
    RUN_TEST(test_log_rejects_incoherent_diagnostic_without_modifying_it);
    RUN_TEST(test_log_no_sinks_returns_no_sinks);
    RUN_TEST(test_log_no_sinks_takes_precedence_over_logger_level_filter);
    RUN_TEST(test_log_invalid_format_wins_over_no_sinks_and_filter);
    RUN_TEST(test_log_simple_returns_status_for_invalid_args);
    RUN_TEST(test_log_simple_returns_ok_for_filtered_message);
    return UNITY_END();
}
