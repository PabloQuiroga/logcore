/* TRACEABILITY: exempt - test infrastructure hooks; supports RF/RNF tests but is not a product requirement test. */
#include "unity.h"
#include "internal/logcore_test_hooks.h"
#include "internal/logcore_internal_alloc.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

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

static void test_allocator_hook_routes_calls(void) {
    AllocSpy spy = {0, 0, SIZE_MAX};
    LogCoreTestAllocator a = {spy_alloc, spy_dealloc, &spy};
    TEST_ASSERT_TRUE(logcore_test_set_allocator(&a));
    void *p = logcore_internal_alloc(32);
    TEST_ASSERT_NOT_NULL(p);
    logcore_internal_free(p);
    TEST_ASSERT_EQUAL_UINT(1, (unsigned)spy.alloc_calls);
    TEST_ASSERT_EQUAL_UINT(1, (unsigned)spy.free_calls);
}

static void test_allocator_hook_can_force_failure(void) {
    AllocSpy spy = {0, 0, 1};
    LogCoreTestAllocator a = {spy_alloc, spy_dealloc, &spy};
    TEST_ASSERT_TRUE(logcore_test_set_allocator(&a));
    TEST_ASSERT_NULL(logcore_internal_alloc(16));
    TEST_ASSERT_EQUAL_UINT(1, (unsigned)spy.alloc_calls);
}

static void test_mutex_hook_reports_failure(void) {
    int calls = 0;
    LogCoreTestPlatformHooks h = {fail_mutex_init, &calls};
    TEST_ASSERT_TRUE(logcore_test_set_platform_hooks(&h));
    TEST_ASSERT_TRUE(logcore_internal_mutex_init_should_fail());
    TEST_ASSERT_EQUAL_INT(1, calls);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_allocator_hook_routes_calls);
    RUN_TEST(test_allocator_hook_can_force_failure);
    RUN_TEST(test_mutex_hook_reports_failure);
    return UNITY_END();
}
