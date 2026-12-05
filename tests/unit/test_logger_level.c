#include "logcore/logcore.h"
#include "unity.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* RF-002 — logger level configuration and query contract. */

void setUp(void) {
}

void tearDown(void) {
}

static void destroy_logger(Logger **logger) {
    if (logger != NULL && *logger != NULL) {
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(logger));
    }
}

static void test_get_level_returns_initial_info(void) {
    Logger *logger = NULL;
    LogLevel level = LOG_LEVEL_TRACE;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_level(logger, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_INFO, level);

    destroy_logger(&logger);
}

static void test_set_level_accepts_all_valid_levels(void) {
    static const LogLevel levels[] = {
        LOG_LEVEL_TRACE,
        LOG_LEVEL_DEBUG,
        LOG_LEVEL_INFO,
        LOG_LEVEL_WARN,
        LOG_LEVEL_ERROR,
        LOG_LEVEL_FATAL
    };
    Logger *logger = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));

    for (size_t i = 0; i < sizeof(levels) / sizeof(levels[0]); i++) {
        LogLevel got = (LogLevel)-1;
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_level(logger, levels[i]));
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_level(logger, &got));
        TEST_ASSERT_EQUAL_INT(levels[i], got);
    }

    destroy_logger(&logger);
}

static void test_set_level_rejects_level_below_range(void) {
    Logger *logger = NULL;
    LogLevel level = (LogLevel)-1;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_set_level(logger, (LogLevel)-1));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_level(logger, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_INFO, level);

    destroy_logger(&logger);
}

static void test_set_level_rejects_level_above_range(void) {
    Logger *logger = NULL;
    LogLevel level = (LogLevel)-1;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_set_level(logger, (LogLevel)6));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_level(logger, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_INFO, level);

    destroy_logger(&logger);
}

static void test_set_level_rejects_null_logger(void) {
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_set_level(NULL, LOG_LEVEL_DEBUG));
}

static void test_get_level_rejects_null_logger(void) {
    LogLevel level = LOG_LEVEL_TRACE;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_get_level(NULL, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_TRACE, level);
}

static void test_get_level_rejects_null_out_level(void) {
    Logger *logger = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_get_level(logger, NULL));
    destroy_logger(&logger);
}

static void test_get_level_does_not_modify_out_level_on_invalid_argument(void) {
    LogLevel level = (LogLevel)42;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_get_level(NULL, &level));
    TEST_ASSERT_EQUAL_INT((LogLevel)42, level);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_get_level_returns_initial_info);
    RUN_TEST(test_set_level_accepts_all_valid_levels);
    RUN_TEST(test_set_level_rejects_level_below_range);
    RUN_TEST(test_set_level_rejects_level_above_range);
    RUN_TEST(test_set_level_rejects_null_logger);
    RUN_TEST(test_get_level_rejects_null_logger);
    RUN_TEST(test_get_level_rejects_null_out_level);
    RUN_TEST(test_get_level_does_not_modify_out_level_on_invalid_argument);
    return UNITY_END();
}
