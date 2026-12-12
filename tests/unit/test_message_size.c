#include "unity.h"

#include "logcore/logcore.h"
#include "internal/logcore_test_hooks.h"

#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static Logger *g_logger = NULL;
static Sink *g_sink = NULL;

typedef struct {
    char *data;
    size_t size;
    size_t write_count;
} CaptureSink;

static CaptureSink g_capture;

static LogStatus capture_write(void *user_data, const char *record, size_t record_size) {
    CaptureSink *cap = (CaptureSink *)user_data;
    if (cap == NULL || record == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    free(cap->data);
    cap->data = (char *)malloc(record_size);
    if (cap->data == NULL) {
        cap->size = 0;
        return LOG_STATUS_OUT_OF_MEMORY;
    }
    memcpy(cap->data, record, record_size);
    cap->size = record_size;
    cap->write_count++;
    return LOG_STATUS_OK;
}

static void capture_reset(void) {
    free(g_capture.data);
    g_capture.data = NULL;
    g_capture.size = 0;
    g_capture.write_count = 0;
}

static void destroy_logger(Logger **logger) {
    if (logger != NULL && *logger != NULL) {
        (void)logcore_logger_destroy(logger);
    }
}

void setUp(void) {
    g_logger = NULL;
    g_sink = NULL;
    capture_reset();
    logcore_test_reset_all();
}

void tearDown(void) {
    destroy_logger(&g_logger);
    g_logger = NULL;
    g_sink = NULL;
    capture_reset();
    logcore_test_reset_all();
}

static void test_log_uses_vsnprintf_length_and_does_not_include_nul_in_record(void) {
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    LogDiagnostic diagnostic = {0};
    const char *message = "hello-012-ABCDEFGHIJKLMNOPQRSTUVWXYZ";

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&g_logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_custom_sink_create(capture_write, NULL, NULL, &g_capture, &g_sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(g_logger, &g_sink));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_logger_log(g_logger, LOG_LEVEL_INFO, &result, &diagnostic, "msg=%s-%d", message, 42));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_OK, result);
    TEST_ASSERT_EQUAL_UINT64(1U, (uint64_t)g_capture.write_count);
    TEST_ASSERT_TRUE(g_capture.size > 0U);
    TEST_ASSERT_NOT_NULL(g_capture.data);
    TEST_ASSERT_EQUAL_CHAR('\n', g_capture.data[g_capture.size - 1U]);

    {
        char expected_message[128];
        char *record_copy;
        int n = snprintf(expected_message, sizeof(expected_message), "msg=%s-%d", message, 42);
        TEST_ASSERT_TRUE(n > 0);
        record_copy = (char *)malloc(g_capture.size + 1U);
        TEST_ASSERT_NOT_NULL(record_copy);
        memcpy(record_copy, g_capture.data, g_capture.size);
        record_copy[g_capture.size] = '\0';
        TEST_ASSERT_NOT_NULL(strstr(record_copy, expected_message));
        free(record_copy);
    }

    /* record delivered to sink must not include trailing NUL */
    {
        size_t i;
        for (i = 0; i < g_capture.size; i++) {
            TEST_ASSERT_NOT_EQUAL_CHAR('\0', g_capture.data[i]);
        }
    }
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_log_uses_vsnprintf_length_and_does_not_include_nul_in_record);
    return UNITY_END();
}
