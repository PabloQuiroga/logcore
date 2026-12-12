#include "logcore/logcore.h"
#include "internal/logcore_test_hooks.h"
#include "unity.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

/* RF-001 — creation contract and initial state. */

typedef struct {
    size_t alloc_calls;
    size_t free_calls;
    size_t fail_at;
} AllocSpy;

static void *spy_alloc(size_t size, void *user_data) {
    AllocSpy *spy = (AllocSpy *)user_data;
    spy->alloc_calls++;
    if (spy->fail_at != SIZE_MAX && spy->alloc_calls == spy->fail_at) {
        return NULL;
    }
    return malloc(size);
}

static void spy_dealloc(void *ptr, void *user_data) {
    AllocSpy *spy = (AllocSpy *)user_data;
    spy->free_calls++;
    free(ptr);
}

static LogCoreTestMutexInitResult fail_mutex_init(void *user_data) {
    int *calls = (int *)user_data;
    (*calls)++;
    return LOGCORE_TEST_MUTEX_INIT_FAIL;
}

void setUp(void) {
    logcore_test_reset_all();
}

void tearDown(void) {
    logcore_test_reset_all();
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

static void test_create_oom_does_not_publish_partial_instance(void) {
    AllocSpy spy = {0, 0, 1};
    LogCoreTestAllocator alloc = { spy_alloc, spy_dealloc, &spy };
    Logger *logger = (Logger *)(uintptr_t)0x1;

    TEST_ASSERT_TRUE(logcore_test_set_allocator(&alloc));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OUT_OF_MEMORY, logcore_logger_create(&logger));
    TEST_ASSERT_NULL(logger);
    TEST_ASSERT_EQUAL_UINT(1U, (unsigned int)spy.alloc_calls);
    TEST_ASSERT_EQUAL_UINT(0U, (unsigned int)spy.free_calls);
}

static void test_create_mutex_init_failure_releases_partial_resources(void) {
    AllocSpy spy = {0, 0, SIZE_MAX};
    LogCoreTestAllocator alloc = { spy_alloc, spy_dealloc, &spy };
    int mutex_init_calls = 0;
    LogCoreTestPlatformHooks hooks = { fail_mutex_init, &mutex_init_calls };
    Logger *logger = (Logger *)(uintptr_t)0x1;

    TEST_ASSERT_TRUE(logcore_test_set_allocator(&alloc));
    TEST_ASSERT_TRUE(logcore_test_set_platform_hooks(&hooks));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_PLATFORM_FAILURE, logcore_logger_create(&logger));
    TEST_ASSERT_NULL(logger);
    TEST_ASSERT_EQUAL_INT(1, mutex_init_calls);
    TEST_ASSERT_EQUAL_UINT(1U, (unsigned int)spy.alloc_calls);
    TEST_ASSERT_EQUAL_UINT(1U, (unsigned int)spy.free_calls);
}

static void test_destroy_rejects_null_logger(void) {
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_destroy(NULL));
}

static void test_destroy_with_null_logger_pointer_returns_ok(void) {
    Logger *logger = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&logger));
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
    RUN_TEST(test_create_oom_does_not_publish_partial_instance);
    RUN_TEST(test_create_mutex_init_failure_releases_partial_resources);
    RUN_TEST(test_destroy_rejects_null_logger);
    RUN_TEST(test_destroy_with_null_logger_pointer_returns_ok);
    return UNITY_END();
}
