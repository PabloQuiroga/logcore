#include "logcore/logcore.h"
#include "internal/logcore_test_hooks.h"
#include "platform/logcore_platform.h"
#include "unity.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
#else
  #include <pthread.h>
  #include <time.h>
#endif

/* RF-004 — logger name contract. */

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

static void test_set_name_stores_copy_and_get_name_returns_it(void) {
    Logger *logger = NULL;
    const char *name = "sentinel";

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_name(logger, "app"));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_name(logger, &name));
    TEST_ASSERT_NOT_NULL(name);
    TEST_ASSERT_EQUAL_STRING("app", name);

    destroy_logger(&logger);
}

static void test_set_name_copies_input_buffer(void) {
    Logger *logger = NULL;
    char input[] = "service";
    const char *name = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_name(logger, input));
    input[0] = 'X';
    input[1] = '\0';

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_name(logger, &name));
    TEST_ASSERT_EQUAL_STRING("service", name);

    destroy_logger(&logger);
}

static void test_set_name_null_clears_name(void) {
    Logger *logger = NULL;
    const char *name = "sentinel";

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_name(logger, "app"));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_name(logger, NULL));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_name(logger, &name));
    TEST_ASSERT_NULL(name);

    destroy_logger(&logger);
}

static void test_set_name_rejects_empty_string_and_preserves_previous(void) {
    Logger *logger = NULL;
    const char *name = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_name(logger, "keep"));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_set_name(logger, ""));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_name(logger, &name));
    TEST_ASSERT_EQUAL_STRING("keep", name);

    destroy_logger(&logger);
}

static void test_set_name_rejects_null_logger(void) {
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_set_name(NULL, "app"));
}

static void test_get_name_rejects_null_logger_and_preserves_out(void) {
    const char *name = (const char *)(uintptr_t)0x1;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_get_name(NULL, &name));
    TEST_ASSERT_EQUAL_PTR((const char *)(uintptr_t)0x1, name);
}

static void test_get_name_rejects_null_out_name(void) {
    Logger *logger = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_get_name(logger, NULL));
    destroy_logger(&logger);
}

static void test_copy_name_copies_name_and_required_size(void) {
    Logger *logger = NULL;
    char buffer[8] = {0};
    size_t required = 0;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_name(logger, "app"));

    memset(buffer, 'X', sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_copy_name(logger, buffer, sizeof(buffer), &required));
    TEST_ASSERT_EQUAL_UINT(4U, (unsigned int)required);
    TEST_ASSERT_EQUAL_STRING("app", buffer);

    destroy_logger(&logger);
}

static void test_copy_name_when_no_name_returns_ok_zero_and_keeps_buffer(void) {
    Logger *logger = NULL;
    char buffer[4] = {'X', 'X', 'X', 'X'};
    size_t required = 99;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_copy_name(logger, buffer, sizeof(buffer), &required));
    TEST_ASSERT_EQUAL_UINT(0U, (unsigned int)required);
    TEST_ASSERT_EQUAL_CHAR('X', buffer[0]);

    destroy_logger(&logger);
}

static void test_copy_name_reports_buffer_too_small_without_modifying_buffer(void) {
    Logger *logger = NULL;
    char buffer[3] = {'A', 'B', 'C'};
    size_t required = 0;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_name(logger, "app"));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_BUFFER_TOO_SMALL,
                          logcore_logger_copy_name(logger, buffer, sizeof(buffer), &required));
    TEST_ASSERT_EQUAL_UINT(4U, (unsigned int)required);
    TEST_ASSERT_EQUAL_CHAR('A', buffer[0]);
    TEST_ASSERT_EQUAL_CHAR('B', buffer[1]);
    TEST_ASSERT_EQUAL_CHAR('C', buffer[2]);

    destroy_logger(&logger);
}

static void test_copy_name_rejects_invalid_arguments(void) {
    Logger *logger = NULL;
    char buffer[4] = {0};
    size_t required = 77;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_name(logger, "app"));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_copy_name(NULL, buffer, sizeof(buffer), &required));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_copy_name(logger, buffer, sizeof(buffer), NULL));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_copy_name(logger, NULL, 1, &required));
    /* buffer NULL is allowed only when buffer_size == 0: query size reports required and BUFFER_TOO_SMALL */
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_BUFFER_TOO_SMALL, logcore_logger_copy_name(logger, NULL, 0, &required));
    TEST_ASSERT_EQUAL_UINT(4U, (unsigned int)required);

    destroy_logger(&logger);
}

static void test_set_name_oom_preserves_previous_name(void) {
    Logger *logger = NULL;
    AllocSpy spy = {0, 0, SIZE_MAX};
    LogCoreTestAllocator alloc = {spy_alloc, spy_dealloc, &spy};
    const char *name = NULL;

    TEST_ASSERT_TRUE(logcore_test_set_allocator(&alloc));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_name(logger, "keep"));

    /* Force next allocation (the new name copy) to fail. */
    spy.fail_at = spy.alloc_calls + 1;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OUT_OF_MEMORY, logcore_logger_set_name(logger, "new-name"));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_name(logger, &name));
    TEST_ASSERT_EQUAL_STRING("keep", name);

    /* logger + "keep" allocated and freed; failed alloc returned NULL (counted, not freed). */
    destroy_logger(&logger);
    TEST_ASSERT_EQUAL_UINT(spy.alloc_calls - 1U, spy.free_calls);
}

typedef struct {
    Logger *logger;
    logcore_atomic_int_t running;
    logcore_atomic_int_t failed;
} NameWorker;

#if defined(_WIN32)
static DWORD WINAPI set_name_worker(void *arg) {
    NameWorker *w = (NameWorker *)arg;
    const char *names[] = {"alpha", "beta", "gamma", "delta"};
    for (int i = 0; logcore_atomic_int_load(&w->running) != 0; i++) {
        const char *value = (i % 5 == 4) ? NULL : names[i % 4];
        LogStatus st = logcore_logger_set_name(w->logger, value);
        if (st != LOG_STATUS_OK) {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
    }
    return 0;
}

static DWORD WINAPI read_name_worker(void *arg) {
    NameWorker *w = (NameWorker *)arg;
    while (logcore_atomic_int_load(&w->running) != 0) {
        /* get_name returns internal pointer; do not dereference it here because a
         * concurrent set_name may replace/free it after get_name unlocks (RF-004). */
        const char *name = (const char *)(uintptr_t)0x1;
        if (logcore_logger_get_name(w->logger, &name) != LOG_STATUS_OK) {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
        char buf[16];
        size_t required = 0;
        LogStatus st = logcore_logger_copy_name(w->logger, buf, sizeof(buf), &required);
        if (st != LOG_STATUS_OK && st != LOG_STATUS_BUFFER_TOO_SMALL) {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
        if (st == LOG_STATUS_OK && required > 0 && buf[required - 1] != '\0') {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
    }
    return 0;
}
#else
static void *set_name_worker(void *arg) {
    NameWorker *w = (NameWorker *)arg;
    const char *names[] = {"alpha", "beta", "gamma", "delta"};
    for (int i = 0; logcore_atomic_int_load(&w->running) != 0; i++) {
        const char *value = (i % 5 == 4) ? NULL : names[i % 4];
        LogStatus st = logcore_logger_set_name(w->logger, value);
        if (st != LOG_STATUS_OK) {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
    }
    return NULL;
}

static void *read_name_worker(void *arg) {
    NameWorker *w = (NameWorker *)arg;
    while (logcore_atomic_int_load(&w->running) != 0) {
        /* get_name returns internal pointer; do not dereference it here because a
         * concurrent set_name may replace/free it after get_name unlocks (RF-004). */
        const char *name = (const char *)(uintptr_t)0x1;
        if (logcore_logger_get_name(w->logger, &name) != LOG_STATUS_OK) {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
        char buf[16];
        size_t required = 0;
        LogStatus st = logcore_logger_copy_name(w->logger, buf, sizeof(buf), &required);
        if (st != LOG_STATUS_OK && st != LOG_STATUS_BUFFER_TOO_SMALL) {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
        if (st == LOG_STATUS_OK && required > 0 && buf[required - 1] != '\0') {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
    }
    return NULL;
}
#endif

static void test_name_operations_are_safe_under_concurrency(void) {
    Logger *logger = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));

    NameWorker worker;
    worker.logger = logger;
    logcore_atomic_int_init(&worker.running, 1);
    logcore_atomic_int_init(&worker.failed, 0);

#if defined(_WIN32)
    HANDLE threads[4];
    threads[0] = CreateThread(NULL, 0, set_name_worker, &worker, 0, NULL);
    threads[1] = CreateThread(NULL, 0, set_name_worker, &worker, 0, NULL);
    threads[2] = CreateThread(NULL, 0, read_name_worker, &worker, 0, NULL);
    threads[3] = CreateThread(NULL, 0, read_name_worker, &worker, 0, NULL);
    TEST_ASSERT_NOT_NULL(threads[0]);
    TEST_ASSERT_NOT_NULL(threads[1]);
    TEST_ASSERT_NOT_NULL(threads[2]);
    TEST_ASSERT_NOT_NULL(threads[3]);

    Sleep(200);
    logcore_atomic_int_store(&worker.running, 0);
    WaitForMultipleObjects(4, threads, TRUE, INFINITE);
    CloseHandle(threads[0]);
    CloseHandle(threads[1]);
    CloseHandle(threads[2]);
    CloseHandle(threads[3]);
#else
    pthread_t threads[4];
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[0], NULL, set_name_worker, &worker));
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[1], NULL, set_name_worker, &worker));
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[2], NULL, read_name_worker, &worker));
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[3], NULL, read_name_worker, &worker));

    struct timespec ts = {0, 200 * 1000 * 1000};
    nanosleep(&ts, NULL);
    logcore_atomic_int_store(&worker.running, 0);

    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_join(threads[i], NULL));
    }
#endif

    TEST_ASSERT_EQUAL_INT(0, logcore_atomic_int_load(&worker.failed));
    destroy_logger(&logger);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_set_name_stores_copy_and_get_name_returns_it);
    RUN_TEST(test_set_name_copies_input_buffer);
    RUN_TEST(test_set_name_null_clears_name);
    RUN_TEST(test_set_name_rejects_empty_string_and_preserves_previous);
    RUN_TEST(test_set_name_rejects_null_logger);
    RUN_TEST(test_get_name_rejects_null_logger_and_preserves_out);
    RUN_TEST(test_get_name_rejects_null_out_name);
    RUN_TEST(test_copy_name_copies_name_and_required_size);
    RUN_TEST(test_copy_name_when_no_name_returns_ok_zero_and_keeps_buffer);
    RUN_TEST(test_copy_name_reports_buffer_too_small_without_modifying_buffer);
    RUN_TEST(test_copy_name_rejects_invalid_arguments);
    RUN_TEST(test_set_name_oom_preserves_previous_name);
    RUN_TEST(test_name_operations_are_safe_under_concurrency);
    return UNITY_END();
}
