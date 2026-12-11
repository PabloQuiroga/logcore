#include "logcore/custom_sink.h"
#include "logcore/logcore.h"
#include "internal/logcore_test_hooks.h"
#include "platform/logcore_platform.h"
#include "unity.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
#else
  #include <pthread.h>
#endif

/* RNF-016 — stress test: N threads x M messages, no unexpected loss/corruption. */

typedef struct {
    logcore_atomic_int_t count;
    logcore_atomic_int_t bad;
} StressSinkCtx;

static LogStatus stress_sink_write(void *user_data, const char *record, size_t record_size) {
    StressSinkCtx *ctx = (StressSinkCtx *)user_data;
    if (ctx == NULL || record == NULL || record_size == 0) {
        if (ctx != NULL) {
            logcore_atomic_int_fetch_add(&ctx->bad, 1);
        }
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    /* Minimal integrity check: formatted record is NUL-terminated and non-empty. */
    if (record[record_size - 1] != '\n') {
        logcore_atomic_int_fetch_add(&ctx->bad, 1);
        return LOG_STATUS_INTERNAL_ERROR;
    }
    logcore_atomic_int_fetch_add(&ctx->count, 1);
    return LOG_STATUS_OK;
}

typedef struct {
    Logger *logger;
    int messages;
    logcore_atomic_int_t failures;
} StressWorker;

#if defined(_WIN32)
static DWORD WINAPI stress_worker(void *arg) {
    StressWorker *w = (StressWorker *)arg;
    for (int i = 0; i < w->messages; i++) {
        LogResult result = LOG_RESULT_NOT_EXECUTED;
        LogDiagnostic diag = {0};
        LogStatus st = logcore_logger_log(w->logger, LOG_LEVEL_INFO, &result, &diag,
                                          "stress msg %d", i);
        if (st != LOG_STATUS_OK || result != LOG_RESULT_OK ||
            diag.sink_errors_count != 0 || diag.sink_errors_total != 0 || diag.sink_errors_truncated) {
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
    }
    return 0;
}
#else
static void *stress_worker(void *arg) {
    StressWorker *w = (StressWorker *)arg;
    for (int i = 0; i < w->messages; i++) {
        LogResult result = LOG_RESULT_NOT_EXECUTED;
        LogDiagnostic diag = {0};
        LogStatus st = logcore_logger_log(w->logger, LOG_LEVEL_INFO, &result, &diag,
                                          "stress msg %d", i);
        if (st != LOG_STATUS_OK || result != LOG_RESULT_OK ||
            diag.sink_errors_count != 0 || diag.sink_errors_total != 0 || diag.sink_errors_truncated) {
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
    }
    return NULL;
}
#endif

static void destroy_logger(Logger **logger) {
    if (logger != NULL && *logger != NULL) {
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(logger));
    }
}

static void destroy_sink(Sink **sink) {
    if (sink == NULL || *sink == NULL) {
        return;
    }
    LogSinkType type = LOG_SINK_TYPE_CUSTOM;
    if (logcore_sink_get_type(*sink, &type) != LOG_STATUS_OK) {
        return;
    }
    if (type == LOG_SINK_TYPE_CONSOLE) {
        (void)logcore_console_sink_destroy(sink);
    } else if (type == LOG_SINK_TYPE_FILE) {
        (void)logcore_file_sink_destroy(sink);
    } else {
        (void)logcore_custom_sink_destroy(sink);
    }
}

void setUp(void) {
    logcore_test_reset_all();
}

void tearDown(void) {
    logcore_test_reset_all();
}

static void test_stress_concurrent_log_calls_no_loss(void) {
    enum { N_THREADS = 4, M_MESSAGES = 500 };
    Logger *logger = NULL;
    Sink *sink = NULL;
    StressSinkCtx ctx;

    logcore_atomic_int_init(&ctx.count, 0);
    logcore_atomic_int_init(&ctx.bad, 0);

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_level(logger, LOG_LEVEL_TRACE));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK,
                          logcore_custom_sink_create(stress_sink_write, NULL, NULL, &ctx, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));
    TEST_ASSERT_NULL(sink);

    StressWorker workers[N_THREADS];
    for (int i = 0; i < N_THREADS; i++) {
        workers[i].logger = logger;
        workers[i].messages = M_MESSAGES;
        logcore_atomic_int_init(&workers[i].failures, 0);
    }

#if defined(_WIN32)
    HANDLE threads[N_THREADS];
    for (int i = 0; i < N_THREADS; i++) {
        threads[i] = CreateThread(NULL, 0, stress_worker, &workers[i], 0, NULL);
        TEST_ASSERT_NOT_NULL(threads[i]);
    }
    WaitForMultipleObjects(N_THREADS, threads, TRUE, INFINITE);
    for (int i = 0; i < N_THREADS; i++) {
        CloseHandle(threads[i]);
    }
#else
    pthread_t threads[N_THREADS];
    for (int i = 0; i < N_THREADS; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[i], NULL, stress_worker, &workers[i]));
    }
    for (int i = 0; i < N_THREADS; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_join(threads[i], NULL));
    }
#endif

    for (int i = 0; i < N_THREADS; i++) {
        TEST_ASSERT_EQUAL_INT(0, logcore_atomic_int_load(&workers[i].failures));
    }
    TEST_ASSERT_EQUAL_INT(0, logcore_atomic_int_load(&ctx.bad));
    TEST_ASSERT_EQUAL_INT(N_THREADS * M_MESSAGES, logcore_atomic_int_load(&ctx.count));

    destroy_logger(&logger);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_stress_concurrent_log_calls_no_loss);
    return UNITY_END();
}
