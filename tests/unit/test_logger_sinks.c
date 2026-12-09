#include "logcore/logcore.h"
#include "internal/logcore_test_hooks.h"
#include "unity.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* RF-005 — logger sink incorporation/distribution container. */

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

static LogStatus test_write(void *user_data, const char *record, size_t record_size) {
    (void)user_data;
    (void)record;
    (void)record_size;
    return LOG_STATUS_OK;
}

void setUp(void) {
    logcore_test_reset_all();
}

void tearDown(void) {
    logcore_test_reset_all();
}

static void destroy_logger(Logger **logger) {
    if (logger != NULL && *logger != NULL) {
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(logger));
    }
}

static void test_add_sink_transfers_ownership_and_clears_pointer(void) {
    Logger *logger = NULL;
    Sink *sink = NULL;
    size_t count = 99;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &sink));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));
    TEST_ASSERT_NULL(sink);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_sink_count(logger, &count));
    TEST_ASSERT_EQUAL_UINT(1U, (unsigned int)count);

    destroy_logger(&logger);
}

static void test_add_sink_preserves_insertion_order(void) {
    Logger *logger = NULL;
    Sink *s1 = NULL;
    Sink *s2 = NULL;
    Sink *s3 = NULL;
    const Sink *got = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &s1));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &s2));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &s3));

    Sink *p1 = s1;
    Sink *p2 = s2;
    Sink *p3 = s3;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &s1));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &s2));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &s3));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_sink(logger, 0, &got));
    TEST_ASSERT_EQUAL_PTR(p1, got);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_sink(logger, 1, &got));
    TEST_ASSERT_EQUAL_PTR(p2, got);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_sink(logger, 2, &got));
    TEST_ASSERT_EQUAL_PTR(p3, got);

    destroy_logger(&logger);
}

static void test_add_sink_rejects_null_args(void) {
    Logger *logger = NULL;
    Sink *sink = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_add_sink(NULL, &sink));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_add_sink(logger, NULL));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_add_sink(logger, &sink));
    destroy_logger(&logger);
}

static void test_add_sink_rejects_already_transferred_sink(void) {
    Logger *logger1 = NULL;
    Logger *logger2 = NULL;
    Sink *sink = NULL;
    Sink *sink_copy = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger1));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger2));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &sink));

    sink_copy = sink; /* deliberate test-only alias to probe NOT_APPLICABLE after transfer */
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger1, &sink));
    TEST_ASSERT_NULL(sink);

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_NOT_APPLICABLE, logcore_logger_add_sink(logger2, &sink_copy));
    TEST_ASSERT_NOT_NULL(sink_copy); /* not modified on failure */

    destroy_logger(&logger1);
    destroy_logger(&logger2);
}

static void test_get_sink_validates_args_and_range(void) {
    Logger *logger = NULL;
    Sink *sink = NULL;
    const Sink *out = (const Sink *)(uintptr_t)0x1;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_get_sink(NULL, 0, &out));
    TEST_ASSERT_EQUAL_PTR((const Sink *)(uintptr_t)0x1, out);

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_get_sink(logger, 0, NULL));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_get_sink(logger, 0, &out));
    TEST_ASSERT_EQUAL_PTR((const Sink *)(uintptr_t)0x1, out);

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_get_sink(logger, 1, &out));
    TEST_ASSERT_EQUAL_PTR((const Sink *)(uintptr_t)0x1, out);

    destroy_logger(&logger);
}

static void test_add_sink_oom_does_not_transfer_or_modify_logger(void) {
    Logger *logger = NULL;
    Sink *sink = NULL;
    AllocSpy spy = {0, 0, SIZE_MAX};
    LogCoreTestAllocator alloc = {spy_alloc, spy_dealloc, &spy};
    size_t count = 99;

    TEST_ASSERT_TRUE(logcore_test_set_allocator(&alloc));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &sink));

    /* Next allocation is the logger sink-array growth. */
    spy.fail_at = spy.alloc_calls + 1;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OUT_OF_MEMORY, logcore_logger_add_sink(logger, &sink));
    TEST_ASSERT_NOT_NULL(sink);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_sink_count(logger, &count));
    TEST_ASSERT_EQUAL_UINT(0U, (unsigned int)count);

    /* sink still owned by consumer */
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_destroy(&sink));
    destroy_logger(&logger);
}

static int rf015_destroy_order[2];
static int rf015_destroy_count;

static void rf015_destroy_cb1(void *user_data) {
    (void)user_data;
    rf015_destroy_order[0] = rf015_destroy_count++;
}

static void rf015_destroy_cb2(void *user_data) {
    (void)user_data;
    rf015_destroy_order[1] = rf015_destroy_count++;
}

static void test_destroy_logger_destroys_sinks_lifo(void) {
    Logger *logger = NULL;
    Sink *s1 = NULL;
    Sink *s2 = NULL;

    rf015_destroy_order[0] = -1;
    rf015_destroy_order[1] = -1;
    rf015_destroy_count = 0;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, rf015_destroy_cb1, NULL, &s1));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, rf015_destroy_cb2, NULL, &s2));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &s1));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &s2));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&logger));

    /* LIFO: the last added sink (s2) is destroyed before the first (s1). */
    TEST_ASSERT_EQUAL_INT(0, rf015_destroy_order[1]);
    TEST_ASSERT_EQUAL_INT(1, rf015_destroy_order[0]);
}

static void test_destroy_logger_destroys_attached_sinks(void) {
    Logger *logger = NULL;
    Sink *s1 = NULL;
    Sink *s2 = NULL;
    AllocSpy spy = {0, 0, SIZE_MAX};
    LogCoreTestAllocator alloc = {spy_alloc, spy_dealloc, &spy};

    TEST_ASSERT_TRUE(logcore_test_set_allocator(&alloc));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &s1));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(test_write, NULL, NULL, NULL, &s2));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &s1));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &s2));

    destroy_logger(&logger);
    /* All allocations from logger+2 sinks+container must be freed. */
    TEST_ASSERT_EQUAL_UINT(spy.alloc_calls, spy.free_calls);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_add_sink_transfers_ownership_and_clears_pointer);
    RUN_TEST(test_add_sink_preserves_insertion_order);
    RUN_TEST(test_add_sink_rejects_null_args);
    RUN_TEST(test_add_sink_rejects_already_transferred_sink);
    RUN_TEST(test_get_sink_validates_args_and_range);
    RUN_TEST(test_add_sink_oom_does_not_transfer_or_modify_logger);
    RUN_TEST(test_destroy_logger_destroys_sinks_lifo);
    RUN_TEST(test_destroy_logger_destroys_attached_sinks);
    return UNITY_END();
}
