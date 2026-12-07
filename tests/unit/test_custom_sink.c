#include "logcore/logcore.h"
#include "internal/logcore_test_hooks.h"
#include "unity.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* RF-008 — CustomSink minimal contract. */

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
    if (ptr != NULL) {
        spy->free_calls++;
    }
    free(ptr);
}

typedef struct {
    int destroy_calls;
} UserDataSpy;

static LogStatus test_write(void *user_data, const char *record, size_t record_size) {
    (void)user_data;
    (void)record;
    (void)record_size;
    return LOG_STATUS_OK;
}

static void test_destroy_user_data(void *user_data) {
    UserDataSpy *spy = (UserDataSpy *)user_data;
    if (spy != NULL) {
        spy->destroy_calls++;
    }
}

void setUp(void) {
    logcore_test_reset_all();
}

void tearDown(void) {
    logcore_test_reset_all();
}

static void destroy_custom_sink(Sink **sink) {
    if (sink != NULL && *sink != NULL) {
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_destroy(sink));
    }
}

static void test_create_custom_sink_initializes_public_state(void) {
    Sink *sink = NULL;
    LogSinkType type = (LogSinkType)99;
    uint64_t id = 0;
    bool active = false;
    LogLevel level = LOG_LEVEL_FATAL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &sink));
    TEST_ASSERT_NOT_NULL(sink);

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_get_type(sink, &type));
    TEST_ASSERT_EQUAL_INT(LOG_SINK_TYPE_CUSTOM, type);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_get_id(sink, &id));
    TEST_ASSERT_TRUE(id != 0U);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_is_active(sink, &active));
    TEST_ASSERT_TRUE(active);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_get_level(sink, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_TRACE, level);

    destroy_custom_sink(&sink);
}

static void test_create_rejects_null_out_sink(void) {
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_custom_sink_create(test_write, NULL, NULL, NULL, NULL));
}

static void test_create_rejects_null_write_and_sets_out_sink_null(void) {
    Sink *sink = (Sink *)(uintptr_t)0x1;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_custom_sink_create(NULL, NULL, NULL, NULL, &sink));
    TEST_ASSERT_NULL(sink);
}

static void test_create_accepts_optional_callbacks_and_userdata_null(void) {
    Sink *sink = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &sink));
    destroy_custom_sink(&sink);
}

static void test_create_oom_leaves_out_sink_null_and_does_not_call_destroy(void) {
    AllocSpy spy = {0, 0, 1};
    LogCoreTestAllocator alloc = {spy_alloc, spy_dealloc, &spy};
    UserDataSpy ud = {0};
    Sink *sink = (Sink *)(uintptr_t)0x1;

    TEST_ASSERT_TRUE(logcore_test_set_allocator(&alloc));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OUT_OF_MEMORY,
                          logcore_custom_sink_create(test_write, NULL, test_destroy_user_data, &ud, &sink));
    TEST_ASSERT_NULL(sink);
    TEST_ASSERT_EQUAL_INT(0, ud.destroy_calls);
    TEST_ASSERT_EQUAL_UINT(spy.alloc_calls - 1U, spy.free_calls);
}

static void test_destroy_rejects_null_pointer_and_null_target(void) {
    Sink *sink = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_custom_sink_destroy(NULL));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_destroy(&sink));
    TEST_ASSERT_NULL(sink);
}

static void test_destroy_releases_sink_and_does_not_call_user_destroy_before_transfer(void) {
    Sink *sink = NULL;
    UserDataSpy ud = {0};

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_custom_sink_create(test_write, NULL, test_destroy_user_data, &ud, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_destroy(&sink));
    TEST_ASSERT_NULL(sink);
    TEST_ASSERT_EQUAL_INT(0, ud.destroy_calls);
}

static void test_sink_getters_validate_arguments(void) {
    Sink *sink = NULL;
    LogSinkType type = LOG_SINK_TYPE_CUSTOM;
    uint64_t id = 7;
    bool active = true;
    LogLevel level = LOG_LEVEL_INFO;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &sink));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_sink_get_type(NULL, &type));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_sink_get_type(sink, NULL));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_sink_get_id(NULL, &id));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_sink_get_id(sink, NULL));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_sink_is_active(NULL, &active));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_sink_is_active(sink, NULL));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_sink_get_level(NULL, &level));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_sink_get_level(sink, NULL));

    destroy_custom_sink(&sink);
}

static void test_set_level_updates_level_while_owned(void) {
    Sink *sink = NULL;
    LogLevel level = LOG_LEVEL_TRACE;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_set_level(sink, LOG_LEVEL_ERROR));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_get_level(sink, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_ERROR, level);

    destroy_custom_sink(&sink);
}

static void test_set_level_rejects_invalid_args_or_level(void) {
    Sink *sink = NULL;
    LogLevel level = LOG_LEVEL_DEBUG;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_sink_set_level(NULL, LOG_LEVEL_WARN));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_sink_set_level(sink, (LogLevel)99));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_get_level(sink, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_TRACE, level);

    destroy_custom_sink(&sink);
}

static void test_created_sinks_have_unique_ids(void) {
    Sink *a = NULL;
    Sink *b = NULL;
    uint64_t id_a = 0;
    uint64_t id_b = 0;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &a));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &b));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_get_id(a, &id_a));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_sink_get_id(b, &id_b));
    TEST_ASSERT_TRUE(id_a != id_b);

    destroy_custom_sink(&a);
    destroy_custom_sink(&b);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_create_custom_sink_initializes_public_state);
    RUN_TEST(test_create_rejects_null_out_sink);
    RUN_TEST(test_create_rejects_null_write_and_sets_out_sink_null);
    RUN_TEST(test_create_accepts_optional_callbacks_and_userdata_null);
    RUN_TEST(test_create_oom_leaves_out_sink_null_and_does_not_call_destroy);
    RUN_TEST(test_destroy_rejects_null_pointer_and_null_target);
    RUN_TEST(test_destroy_releases_sink_and_does_not_call_user_destroy_before_transfer);
    RUN_TEST(test_sink_getters_validate_arguments);
    RUN_TEST(test_set_level_updates_level_while_owned);
    RUN_TEST(test_set_level_rejects_invalid_args_or_level);
    RUN_TEST(test_created_sinks_have_unique_ids);
    return UNITY_END();
}
