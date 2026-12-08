#include "unity.h"

#include "logcore/logcore.h"
#include "internal/logcore_test_hooks.h"

#include <stddef.h>

static Logger *g_logger = NULL;
static Sink *g_sink = NULL;

static void destroy_sink(Sink **sink) {
    if (sink == NULL || *sink == NULL) {
        return;
    }
    LogSinkType type = LOG_SINK_TYPE_CUSTOM;
    if (logcore_sink_get_type(*sink, &type) != LOG_STATUS_OK) {
        return;
    }
    if (type == LOG_SINK_TYPE_CONSOLE) {
        (void)logcore_console_sink_destroy(sink);
    } else if (type == LOG_SINK_TYPE_FILE) {
        (void)logcore_file_sink_destroy(sink);
    } else {
        (void)logcore_custom_sink_destroy(sink);
    }
}

static void destroy_logger(Logger **logger) {
    if (logger != NULL && *logger != NULL) {
        (void)logcore_logger_destroy(logger);
    }
}

void setUp(void) {
    g_logger = NULL;
    g_sink = NULL;
    logcore_test_reset_all();
}

void tearDown(void) {
    destroy_logger(&g_logger);
    destroy_sink(&g_sink);
    g_logger = NULL;
    g_sink = NULL;
    logcore_test_reset_all();
}

static void test_log_accepts_star_width_format_specifier(void) {
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    LogDiagnostic diagnostic = {0};

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&g_logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_console_sink_create(&g_sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(g_logger, &g_sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_level(g_logger, LOG_LEVEL_FATAL));

    /* Format is accepted: level filter applies after format validation and sink presence. */
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(g_logger, LOG_LEVEL_INFO, &result, &diagnostic, "value=%*d", 5, 42));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_FILTERED, result);
    TEST_ASSERT_NULL(diagnostic.sink_errors);
}

static void test_log_rejects_positional_format_specifier(void) {
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    LogDiagnostic diagnostic = {0};

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&g_logger));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(g_logger, LOG_LEVEL_INFO, &result, &diagnostic, "%2$d", 1));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_INVALID_FORMAT, result);
    TEST_ASSERT_NULL(diagnostic.sink_errors);
}

static void test_log_rejects_incomplete_format_specifier(void) {
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    LogDiagnostic diagnostic = {0};

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&g_logger));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(g_logger, LOG_LEVEL_INFO, &result, &diagnostic, "hello %"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_INVALID_FORMAT, result);
    TEST_ASSERT_NULL(diagnostic.sink_errors);
}

static void test_log_accepts_percent_escape_and_common_iso_c17_specifiers(void) {
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    LogDiagnostic diagnostic = {0};

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&g_logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_console_sink_create(&g_sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(g_logger, &g_sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_level(g_logger, LOG_LEVEL_FATAL));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(g_logger, LOG_LEVEL_INFO, &result, &diagnostic, "100%% %zu", (size_t)7));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_FILTERED, result);
    TEST_ASSERT_NULL(diagnostic.sink_errors);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_log_accepts_star_width_format_specifier);
    RUN_TEST(test_log_rejects_positional_format_specifier);
    RUN_TEST(test_log_rejects_incomplete_format_specifier);
    RUN_TEST(test_log_accepts_percent_escape_and_common_iso_c17_specifiers);
    return UNITY_END();
}
