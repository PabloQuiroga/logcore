#include "logcore/logcore.h"
#include "platform/logcore_platform.h"
#include "unity.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
#else
  #include <pthread.h>
  #include <time.h>
#endif

/* RF-002 — logger level configuration and query contract. */

void setUp(void) {
}

void tearDown(void) {
}

static void destroy_logger(Logger **logger) {
    if (logger != NULL && *logger != NULL) {
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(logger));
    }
}

typedef struct {
    Logger *logger;
    logcore_atomic_int_t running;
    logcore_atomic_int_t failed;
} LevelWorker;

#if defined(_WIN32)
static DWORD WINAPI set_level_worker(void *arg) {
    LevelWorker *w = (LevelWorker *)arg;
    const LogLevel levels[] = {LOG_LEVEL_TRACE, LOG_LEVEL_DEBUG, LOG_LEVEL_INFO, LOG_LEVEL_WARN, LOG_LEVEL_ERROR, LOG_LEVEL_FATAL};
    for (int i = 0; logcore_atomic_int_load(&w->running) != 0; i++) {
        if (logcore_logger_set_level(w->logger, levels[i % 6]) != LOG_STATUS_OK) {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
    }
    return 0;
}

static DWORD WINAPI get_level_worker(void *arg) {
    LevelWorker *w = (LevelWorker *)arg;
    while (logcore_atomic_int_load(&w->running) != 0) {
        LogLevel level = (LogLevel)-1;
        if (logcore_logger_get_level(w->logger, &level) != LOG_STATUS_OK) {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
        if (level < LOG_LEVEL_TRACE || level > LOG_LEVEL_FATAL) {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
    }
    return 0;
}
#else
static void *set_level_worker(void *arg) {
    LevelWorker *w = (LevelWorker *)arg;
    const LogLevel levels[] = {LOG_LEVEL_TRACE, LOG_LEVEL_DEBUG, LOG_LEVEL_INFO, LOG_LEVEL_WARN, LOG_LEVEL_ERROR, LOG_LEVEL_FATAL};
    for (int i = 0; logcore_atomic_int_load(&w->running) != 0; i++) {
        if (logcore_logger_set_level(w->logger, levels[i % 6]) != LOG_STATUS_OK) {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
    }
    return NULL;
}

static void *get_level_worker(void *arg) {
    LevelWorker *w = (LevelWorker *)arg;
    while (logcore_atomic_int_load(&w->running) != 0) {
        LogLevel level = (LogLevel)-1;
        if (logcore_logger_get_level(w->logger, &level) != LOG_STATUS_OK) {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
        if (level < LOG_LEVEL_TRACE || level > LOG_LEVEL_FATAL) {
            logcore_atomic_int_store(&w->failed, 1);
            break;
        }
    }
    return NULL;
}
#endif


static void test_get_level_returns_initial_info(void) {
    Logger *logger = NULL;
    LogLevel level = LOG_LEVEL_TRACE;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_level(logger, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_INFO, level);

    destroy_logger(&logger);
}

static void test_set_level_accepts_all_valid_levels(void) {
    static const LogLevel levels[] = {
        LOG_LEVEL_TRACE,
        LOG_LEVEL_DEBUG,
        LOG_LEVEL_INFO,
        LOG_LEVEL_WARN,
        LOG_LEVEL_ERROR,
        LOG_LEVEL_FATAL
    };
    Logger *logger = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));

    for (size_t i = 0; i < sizeof(levels) / sizeof(levels[0]); i++) {
        LogLevel got = (LogLevel)-1;
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_level(logger, levels[i]));
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_level(logger, &got));
        TEST_ASSERT_EQUAL_INT(levels[i], got);
    }

    destroy_logger(&logger);
}

static void test_set_level_rejects_level_below_range(void) {
    Logger *logger = NULL;
    LogLevel level = (LogLevel)-1;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_set_level(logger, (LogLevel)-1));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_level(logger, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_INFO, level);

    destroy_logger(&logger);
}

static void test_set_level_rejects_level_above_range(void) {
    Logger *logger = NULL;
    LogLevel level = (LogLevel)-1;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_set_level(logger, (LogLevel)6));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_level(logger, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_INFO, level);

    destroy_logger(&logger);
}

static void test_set_level_rejects_null_logger(void) {
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_set_level(NULL, LOG_LEVEL_DEBUG));
}

static void test_get_level_rejects_null_logger(void) {
    LogLevel level = LOG_LEVEL_TRACE;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_get_level(NULL, &level));
    TEST_ASSERT_EQUAL_INT(LOG_LEVEL_TRACE, level);
}

static void test_get_level_rejects_null_out_level(void) {
    Logger *logger = NULL;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_get_level(logger, NULL));
    destroy_logger(&logger);
}

static void test_get_level_does_not_modify_out_level_on_invalid_argument(void) {
    LogLevel level = (LogLevel)42;

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_get_level(NULL, &level));
    TEST_ASSERT_EQUAL_INT((LogLevel)42, level);
}

static void test_set_get_level_are_consistent_under_concurrency(void) {
    Logger *logger = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));

    LevelWorker worker;
    worker.logger = logger;
    logcore_atomic_int_init(&worker.running, 1);
    logcore_atomic_int_init(&worker.failed, 0);
#if defined(_WIN32)
    HANDLE threads[4];
    threads[0] = CreateThread(NULL, 0, set_level_worker, &worker, 0, NULL);
    threads[1] = CreateThread(NULL, 0, set_level_worker, &worker, 0, NULL);
    threads[2] = CreateThread(NULL, 0, get_level_worker, &worker, 0, NULL);
    threads[3] = CreateThread(NULL, 0, get_level_worker, &worker, 0, NULL);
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
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[0], NULL, set_level_worker, &worker));
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[1], NULL, set_level_worker, &worker));
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[2], NULL, get_level_worker, &worker));
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[3], NULL, get_level_worker, &worker));

    struct timespec ts = {0, 200 * 1000 * 1000};
    nanosleep(&ts, NULL);
    logcore_atomic_int_store(&worker.running, 0);

    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_join(threads[i], NULL));
    }
#endif

    TEST_ASSERT_EQUAL_INT(0, logcore_atomic_int_load(&worker.failed));
    LogLevel final_level = (LogLevel)-1;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_level(logger, &final_level));
    TEST_ASSERT_TRUE(final_level >= LOG_LEVEL_TRACE && final_level <= LOG_LEVEL_FATAL);

    destroy_logger(&logger);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_get_level_returns_initial_info);
    RUN_TEST(test_set_level_accepts_all_valid_levels);
    RUN_TEST(test_set_level_rejects_level_below_range);
    RUN_TEST(test_set_level_rejects_level_above_range);
    RUN_TEST(test_set_level_rejects_null_logger);
    RUN_TEST(test_get_level_rejects_null_logger);
    RUN_TEST(test_get_level_rejects_null_out_level);
    RUN_TEST(test_get_level_does_not_modify_out_level_on_invalid_argument);
    RUN_TEST(test_set_get_level_are_consistent_under_concurrency);
    return UNITY_END();
}
