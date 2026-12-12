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

static void expect_format_accepted(const char *format) {
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    LogDiagnostic diagnostic = {0};
    destroy_logger(&g_logger);
    destroy_sink(&g_sink);
    g_logger = NULL;
    g_sink = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&g_logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_console_sink_create(&g_sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(g_logger, &g_sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_level(g_logger, LOG_LEVEL_FATAL));
    /* Format is validated before filtering; FILTERED means parser accepted it. */
    TEST_ASSERT_EQUAL_INT_MESSAGE(LOG_STATUS_OK,
                                  logcore_logger_log(g_logger, LOG_LEVEL_INFO, &result, &diagnostic, format),
                                  format);
    TEST_ASSERT_EQUAL_INT_MESSAGE(LOG_RESULT_FILTERED, result, format);
    TEST_ASSERT_NULL_MESSAGE(diagnostic.sink_errors, format);
}

static void expect_format_rejected(const char *format) {
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    LogDiagnostic diagnostic = {0};
    destroy_logger(&g_logger);
    g_logger = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&g_logger));
    TEST_ASSERT_EQUAL_INT_MESSAGE(LOG_STATUS_OK,
                                  logcore_logger_log(g_logger, LOG_LEVEL_INFO, &result, &diagnostic, format),
                                  format);
    TEST_ASSERT_EQUAL_INT_MESSAGE(LOG_RESULT_INVALID_FORMAT, result, format);
    TEST_ASSERT_NULL_MESSAGE(diagnostic.sink_errors, format);
}

static void test_accepts_all_supported_conversions_and_percent_sequences(void) {
    const char *valid[] = {
        "%%", "%%%%", "%%d%%",
        "%d", "%i", "%o", "%u", "%x", "%X",
        "%f", "%F", "%e", "%E", "%g", "%G", "%a", "%A",
        "%c", "%s", "%p",
        "%08d", "%+d", "% d", "%-10s", "%#x", "%#08X",
        "%.3f", "%10.2f", "%.*f", "%*d", "%*.*s",
        "%hhd", "%hd", "%ld", "%lld", "%jd", "%zd", "%td", "%Lf",
        "%lu", "%llu", "%zu", "%hx", "%hhx",
        "prefix %d middle %s suffix %%",
        ""
    };
    for (size_t i = 0; i < sizeof(valid) / sizeof(valid[0]); i++) {
        expect_format_accepted(valid[i]);
    }
}

static void test_rejects_invalid_incomplete_and_prohibited_formats(void) {
    const char *invalid[] = {
        "%",
        "%5",
        "%.",
        "%l",
        "%h",
        "%hh",
        "%ll",
        "%q",
        "%n",
        "%ln",
        "%hhn",
        "%1$d",
        "%*1$d",
        "%1$*d",
        "hello %",
        "%0"
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        expect_format_rejected(invalid[i]);
    }
}

static unsigned int lcg_next(unsigned int *state) {
    *state = (*state * 1103515245u) + 12345u;
    return (*state >> 16) & 0x7FFFu;
}

static void test_parser_fuzz_deterministic_no_crash(void) {
    /* RNF-014: deterministic fuzz-lite over random-ish strings. The parser
     * must not crash and must return a boolean decision. */
    static const char alphabet[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 %.*#-+hljztL$ndiuoxXfFeEgGaAcsp";
    unsigned int state = 0xC0FFEEu;
    for (int i = 0; i < 2000; i++) {
        char buf[65];
        size_t len = (size_t)(lcg_next(&state) % (sizeof(buf) - 1u));
        for (size_t j = 0; j < len; j++) {
            buf[j] = alphabet[lcg_next(&state) % (sizeof(alphabet) - 1u)];
        }
        buf[len] = '\0';

        LogResult result = LOG_RESULT_NOT_EXECUTED;
        LogDiagnostic diagnostic = {0};
        destroy_logger(&g_logger);
        g_logger = NULL;
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&g_logger));
        const LogStatus st = logcore_logger_log(g_logger, LOG_LEVEL_INFO, &result, &diagnostic, buf);
        /* Parser outcome must be one of the valid format-related outcomes. */
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, st);
        TEST_ASSERT_TRUE(result == LOG_RESULT_INVALID_FORMAT || result == LOG_RESULT_NO_SINKS);
        TEST_ASSERT_NULL(diagnostic.sink_errors);
    }
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_log_accepts_star_width_format_specifier);
    RUN_TEST(test_log_rejects_positional_format_specifier);
    RUN_TEST(test_log_rejects_incomplete_format_specifier);
    RUN_TEST(test_log_accepts_percent_escape_and_common_iso_c17_specifiers);
    RUN_TEST(test_accepts_all_supported_conversions_and_percent_sequences);
    RUN_TEST(test_rejects_invalid_incomplete_and_prohibited_formats);
    RUN_TEST(test_parser_fuzz_deterministic_no_crash);
    return UNITY_END();
}
