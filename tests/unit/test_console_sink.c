#include "logcore/logcore.h"
#include "unity.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* RF-006 — ConsoleSink creation contract (red). */

void setUp(void) {
}

void tearDown(void) {
}

static void destroy_console_sink(Sink **sink) {
    if (sink != NULL && *sink != NULL) {
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_console_sink_destroy(sink));
    }
}

static void test_create_console_sink_initializes_public_state(void) {
    Sink *sink = NULL;
    LogSinkType type = (LogSinkType)99;
    uint64_t id = 0;
    bool active = false;
    LogLevel level = LOG_LEVEL_FATAL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_console_sink_create(&sink));
    TEST_ASSERT_NOT_NULL(sink);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_get_type(sink, &type));
    TEST_ASSERT_EQUAL_INT(LOG_SINK_TYPE_CONSOLE, type);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_get_id(sink, &id));
    TEST_ASSERT_TRUE(id != 0U);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_is_active(sink, &active));
    TEST_ASSERT_TRUE(active);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_get_level(sink, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_TRACE, level);

    destroy_console_sink(&sink);
}

static void test_create_console_sink_rejects_null_out_sink(void) {
    Sink *sink = (Sink *)(uintptr_t)0x1;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_console_sink_create(NULL));
    TEST_ASSERT_NULL(sink);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_create_console_sink_initializes_public_state);
    RUN_TEST(test_create_console_sink_rejects_null_out_sink);
    return UNITY_END();
}
