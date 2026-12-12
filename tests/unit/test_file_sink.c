#include "logcore/logcore.h"
#include "internal/logcore_test_hooks.h"
#include "unity.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
#else
  #include <unistd.h>
#endif

/* RF-007 — FileSink creation contract and distribution. */

static char g_rf007_path[1024];

static void rf007_build_temp_path(void) {
#if defined(_WIN32)
    char tmp[MAX_PATH];
    DWORD n = GetTempPathA((DWORD)sizeof(tmp), tmp);
    if (n == 0 || n >= sizeof(tmp)) {
        strncpy(g_rf007_path, "logcore_rf007_test.log", sizeof(g_rf007_path) - 1);
        g_rf007_path[sizeof(g_rf007_path) - 1] = '\0';
        return;
    }
    snprintf(g_rf007_path, sizeof(g_rf007_path), "%slogcore_rf007_%lu.log",
             tmp, (unsigned long)GetCurrentProcessId());
#else
    const char *tmp = getenv("TMPDIR");
    if (tmp == NULL || tmp[0] == '\0') {
        tmp = "/tmp";
    }
    snprintf(g_rf007_path, sizeof(g_rf007_path), "%s/logcore_rf007_%ld.log",
             tmp, (long)getpid());
#endif
}

static void rf007_remove_file(void) {
    if (g_rf007_path[0] != '\0') {
        (void)remove(g_rf007_path);
    }
}

void setUp(void) {
    rf007_build_temp_path();
    rf007_remove_file();
}

void tearDown(void) {
    rf007_remove_file();
}

static void destroy_sink(Sink **sink) {
    if (sink != NULL && *sink != NULL) {
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_file_sink_destroy(sink));
    }
}

static void destroy_logger(Logger **logger) {
    if (logger != NULL && *logger != NULL) {
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(logger));
    }
}

static int rf007_file_size(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return -1;
    }
    TEST_ASSERT_EQUAL_INT(0, fseek(file, 0, SEEK_END));
    const long size = ftell(file);
    TEST_ASSERT_EQUAL_INT(0, fseek(file, 0, SEEK_SET));
    fclose(file);
    return (int)(size < 0 ? -1 : size);
}

static void test_create_file_sink_rejects_null_out_sink(void) {
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_file_sink_create(g_rf007_path, false, NULL));
}

static void test_create_file_sink_rejects_null_or_empty_path(void) {
    Sink *sink = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_file_sink_create(NULL, false, &sink));
    TEST_ASSERT_NULL(sink);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_file_sink_create("", false, &sink));
    TEST_ASSERT_NULL(sink);
}

static void test_create_file_sink_publishes_file_sink_state(void) {
    Sink *sink = NULL;
    LogSinkType type = (LogSinkType)99;
    uint64_t id = 0;
    bool active = false;
    LogLevel level = LOG_LEVEL_FATAL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_file_sink_create(g_rf007_path, false, &sink));
    TEST_ASSERT_NOT_NULL(sink);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_get_type(sink, &type));
    TEST_ASSERT_EQUAL_INT(LOG_SINK_TYPE_FILE, type);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_get_id(sink, &id));
    TEST_ASSERT_TRUE(id != 0U);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_is_active(sink, &active));
    TEST_ASSERT_TRUE(active);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_get_level(sink, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_TRACE, level);

    destroy_sink(&sink);
}

static void test_create_file_sink_append_false_truncates_file(void) {
    FILE *file = fopen(g_rf007_path, "wb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_UINT64(3U, (uint64_t)fwrite("OLD", 1U, 3U, file));
    TEST_ASSERT_EQUAL_INT(0, fclose(file));

    Sink *sink = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_file_sink_create(g_rf007_path, false, &sink));
    TEST_ASSERT_NOT_NULL(sink);
    destroy_sink(&sink);

    TEST_ASSERT_EQUAL_INT(0, rf007_file_size(g_rf007_path));
}

static void test_create_file_sink_append_true_preserves_content(void) {
    FILE *file = fopen(g_rf007_path, "wb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_UINT64(3U, (uint64_t)fwrite("OLD", 1U, 3U, file));
    TEST_ASSERT_EQUAL_INT(0, fclose(file));

    Sink *sink = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_file_sink_create(g_rf007_path, true, &sink));
    TEST_ASSERT_NOT_NULL(sink);
    TEST_ASSERT_EQUAL_INT(3, rf007_file_size(g_rf007_path));
    destroy_sink(&sink);
}

static void test_create_file_sink_unopenable_path_returns_platform_failure(void) {
    Sink *sink = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_PLATFORM_FAILURE, logcore_file_sink_create("definitely/not/a/real/dir/log.log", false, &sink));
    TEST_ASSERT_NULL(sink);
}

static void test_create_file_sink_duplicate_reserved_path_returns_not_applicable(void) {
    Sink *sink = NULL;
    Sink *second = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_file_sink_create(g_rf007_path, false, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_NOT_APPLICABLE, logcore_file_sink_create(g_rf007_path, false, &second));
    TEST_ASSERT_NULL(second);

    destroy_sink(&sink);
}

static void test_logger_log_writes_record_to_file_sink(void) {
    Logger *logger = NULL;
    Sink *sink = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_file_sink_create(g_rf007_path, true, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));

    LogResult result = LOG_RESULT_NOT_EXECUTED;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_log(logger, LOG_LEVEL_INFO, &result, NULL, "hello"));
    TEST_ASSERT_EQUAL_INT(LOG_RESULT_OK, result);

    destroy_logger(&logger);

    FILE *file = fopen(g_rf007_path, "rb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_INT(0, fseek(file, 0, SEEK_END));
    const long size = ftell(file);
    TEST_ASSERT_EQUAL_INT(0, fseek(file, 0, SEEK_SET));
    const int record_size = (int)(size < 0 ? -1 : size);
    TEST_ASSERT_TRUE(record_size > 0);
    fclose(file);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_create_file_sink_rejects_null_out_sink);
    RUN_TEST(test_create_file_sink_rejects_null_or_empty_path);
    RUN_TEST(test_create_file_sink_publishes_file_sink_state);
    RUN_TEST(test_create_file_sink_append_false_truncates_file);
    RUN_TEST(test_create_file_sink_append_true_preserves_content);
    RUN_TEST(test_create_file_sink_unopenable_path_returns_platform_failure);
    RUN_TEST(test_create_file_sink_duplicate_reserved_path_returns_not_applicable);
    RUN_TEST(test_logger_log_writes_record_to_file_sink);
    return UNITY_END();
}
