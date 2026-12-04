#include "logcore/logcore.h"
#include "unity.h"

#include <stdbool.h>
#include <stddef.h>

/* RF-001 — creation contract and initial state. */

void setUp(void) {
}

void tearDown(void) {
}

static void test_create_rejects_null_out_logger(void) {
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_create(NULL));
}

static void test_create_sets_out_logger_null_before_validations(void) {
    Logger *logger = (Logger *)(uintptr_t)0x1;
    LogStatus status = logcore_logger_create(&logger);

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, status);
    TEST_ASSERT_NOT_NULL(logger);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&logger));
}

static void test_create_initializes_default_level(void) {
    Logger *logger = NULL;
    LogLevel level = (LogLevel)-1;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_level(logger, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_INFO, level);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&logger));
}

static void test_create_initializes_null_name(void) {
    Logger *logger = NULL;
    const char *name = "sentinel";

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_name(logger, &name));
    TEST_ASSERT_NULL(name);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&logger));
}

static void test_create_initializes_zero_sinks(void) {
    Logger *logger = NULL;
    size_t sink_count = 99;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_sink_count(logger, &sink_count));
    TEST_ASSERT_EQUAL_UINT(0U, (unsigned int)sink_count);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&logger));
}

static void test_create_initializes_active_state(void) {
    Logger *logger = NULL;
    bool is_active = false;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_is_active(logger, &is_active));
    TEST_ASSERT_TRUE(is_active);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&logger));
}

static void test_create_produces_independent_instances(void) {
    Logger *first = NULL;
    Logger *second = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&first));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&second));
    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NOT_NULL(second);
    TEST_ASSERT_TRUE(first != second);

    bool first_active = false;
    bool second_active = false;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_is_active(first, &first_active));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_is_active(second, &second_active));
    TEST_ASSERT_TRUE(first_active);
    TEST_ASSERT_TRUE(second_active);

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&first));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&second));
    TEST_ASSERT_NULL(first);
    TEST_ASSERT_NULL(second);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_create_rejects_null_out_logger);
    RUN_TEST(test_create_sets_out_logger_null_before_validations);
    RUN_TEST(test_create_initializes_default_level);
    RUN_TEST(test_create_initializes_null_name);
    RUN_TEST(test_create_initializes_zero_sinks);
    RUN_TEST(test_create_initializes_active_state);
    RUN_TEST(test_create_produces_independent_instances);
    return UNITY_END();
}
