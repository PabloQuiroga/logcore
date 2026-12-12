#include "logcore/custom_sink.h"
#include "logcore/logcore.h"
#include "internal/logcore_internal_alloc.h"
#include "internal/logcore_test_hooks.h"
#include "platform/logcore_platform.h"
#include "unity.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
  #include <io.h>
  #include <fcntl.h>
#else
  #include <pthread.h>
  #include <unistd.h>
  #include <fcntl.h>
  #include <sched.h>
  #include <time.h>
#endif

/* RNF-015 — concurrent logging on the same Logger. */

#define CONC_THREADS 4
#define CONC_MSGS_PER_THREAD 200

typedef struct {
    logcore_atomic_int_t write_calls;
    logcore_atomic_int_t malformed;
} CountSink;

static LogStatus count_write(void *user_data, const char *record, size_t record_size) {
    CountSink *sink = (CountSink *)user_data;
    if (record == NULL || record_size == 0U) {
        logcore_atomic_int_fetch_add(&sink->malformed, 1);
        return LOG_STATUS_INTERNAL_ERROR;
    }
    if (record[record_size - 1U] != '\n') {
        logcore_atomic_int_fetch_add(&sink->malformed, 1);
        return LOG_STATUS_INTERNAL_ERROR;
    }
    /* Basic shape check: starts with ISO-8601 UTC timestamp prefix. */
    if (record_size < 25U || record[4] != '-' || record[10] != 'T' || record[23] != 'Z') {
        logcore_atomic_int_fetch_add(&sink->malformed, 1);
        return LOG_STATUS_INTERNAL_ERROR;
    }
    logcore_atomic_int_fetch_add(&sink->write_calls, 1);
    return LOG_STATUS_OK;
}

static LogCoreTestTimeResult fixed_utc_now(LogCoreUtcTime *out_time, void *user_data) {
    const LogCoreUtcTime *fixed = (const LogCoreUtcTime *)user_data;
    *out_time = *fixed;
    return LOGCORE_TEST_TIME_OK;
}

static void set_fixed_time(void) {
    static LogCoreUtcTime fixed = {2026, 12, 10, 8, 0, 0, 0};
    LogCoreTestPlatformHooks hooks = {0};
    hooks.utc_now = fixed_utc_now;
    hooks.user_data = &fixed;
    TEST_ASSERT_TRUE(logcore_test_set_platform_hooks(&hooks));
}

typedef struct {
    Logger *logger;
    int thread_index;
    logcore_atomic_int_t failures;
    logcore_atomic_int_t last_status;
} LogWorker;

#if defined(_WIN32)
static DWORD WINAPI log_worker(void *arg) {
    LogWorker *w = (LogWorker *)arg;
    for (int i = 0; i < CONC_MSGS_PER_THREAD; i++) {
        LogResult result = LOG_RESULT_NOT_EXECUTED;
        const LogStatus st = logcore_logger_log(w->logger, LOG_LEVEL_INFO, &result, NULL,
                                                "msg-%d-%d", w->thread_index, i);
        if (st != LOG_STATUS_OK || result != LOG_RESULT_OK) {
            logcore_atomic_int_store(&w->last_status, (int)((result << 16) | (st & 0xFFFF)));
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
    }
    return 0;
}
#else
static void *log_worker(void *arg) {
    LogWorker *w = (LogWorker *)arg;
    for (int i = 0; i < CONC_MSGS_PER_THREAD; i++) {
        LogResult result = LOG_RESULT_NOT_EXECUTED;
        const LogStatus st = logcore_logger_log(w->logger, LOG_LEVEL_INFO, &result, NULL,
                                                "msg-%d-%d", w->thread_index, i);
        if (st != LOG_STATUS_OK || result != LOG_RESULT_OK) {
            logcore_atomic_int_store(&w->last_status, (int)((result << 16) | (st & 0xFFFF)));
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
    }
    return NULL;
}
#endif

void setUp(void) {
    logcore_test_reset_all();
}

void tearDown(void) {
    logcore_test_reset_all();
}

static void test_concurrent_log_same_logger_no_lost_or_corrupted_records(void) {
    set_fixed_time();
    Logger *logger = NULL;
    Sink *sink = NULL;
    CountSink cs;
    logcore_atomic_int_init(&cs.write_calls, 0);
    logcore_atomic_int_init(&cs.malformed, 0);

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(count_write, NULL, NULL, &cs, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));

    LogWorker workers[CONC_THREADS];
    for (int i = 0; i < CONC_THREADS; i++) {
        workers[i].logger = logger;
        workers[i].thread_index = i;
        logcore_atomic_int_init(&workers[i].failures, 0);
        logcore_atomic_int_init(&workers[i].last_status, (int)(((LOG_RESULT_OK & 0xFFFF) << 16) | (LOG_STATUS_OK & 0xFFFF)));
    }

#if defined(_WIN32)
    HANDLE threads[CONC_THREADS];
    for (int i = 0; i < CONC_THREADS; i++) {
        threads[i] = CreateThread(NULL, 0, log_worker, &workers[i], 0, NULL);
        TEST_ASSERT_NOT_NULL(threads[i]);
    }
    for (int i = 0; i < CONC_THREADS; i++) {
        TEST_ASSERT_EQUAL_UINT(WAIT_OBJECT_0, (unsigned int)WaitForSingleObject(threads[i], INFINITE));
        TEST_ASSERT_TRUE(CloseHandle(threads[i]));
    }
#else
    pthread_t threads[CONC_THREADS];
    for (int i = 0; i < CONC_THREADS; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[i], NULL, log_worker, &workers[i]));
    }
    for (int i = 0; i < CONC_THREADS; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_join(threads[i], NULL));
    }
#endif

    for (int i = 0; i < CONC_THREADS; i++) {
        const int packed = logcore_atomic_int_load(&workers[i].last_status);
        const int st = packed & 0xFFFF;
        const int res = (packed >> 16) & 0xFFFF;
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&workers[i].failures), "worker reported log failure");
        TEST_ASSERT_EQUAL_INT_MESSAGE((int)LOG_STATUS_OK, st, "worker last_status(status)");
        TEST_ASSERT_EQUAL_INT_MESSAGE((int)LOG_RESULT_OK, res, "worker last_status(result)");
    }
    TEST_ASSERT_EQUAL_INT(0, logcore_atomic_int_load(&cs.malformed));
    TEST_ASSERT_EQUAL_INT(CONC_THREADS * CONC_MSGS_PER_THREAD, logcore_atomic_int_load(&cs.write_calls));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&logger));
}

#define LEVEL_THREADS 2
#define LEVEL_MSGS_PER_THREAD 300
#define LEVEL_TOGGLES 600

typedef struct {
    Logger *logger;
    int thread_index;
    logcore_atomic_int_t failures;
    logcore_atomic_int_t last_status;
    logcore_atomic_int_t ok_count;
    logcore_atomic_int_t filtered_count;
} LevelLogWorker;

typedef struct {
    Logger *logger;
    logcore_atomic_int_t failures;
} LevelSetter;

typedef struct {
    Logger *logger;
    logcore_atomic_int_t failures;
    logcore_atomic_int_t invalid_level;
} LevelGetter;

#if defined(_WIN32)
static DWORD WINAPI level_log_worker(void *arg) {
    LevelLogWorker *w = (LevelLogWorker *)arg;
    for (int i = 0; i < LEVEL_MSGS_PER_THREAD; i++) {
        LogResult result = LOG_RESULT_NOT_EXECUTED;
        const LogStatus st = logcore_logger_log(w->logger, LOG_LEVEL_INFO, &result, NULL,
                                                "lvl-%d-%d", w->thread_index, i);
        if (st != LOG_STATUS_OK || (result != LOG_RESULT_OK && result != LOG_RESULT_FILTERED)) {
            logcore_atomic_int_store(&w->last_status, (int)((result << 16) | (st & 0xFFFF)));
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
        if (result == LOG_RESULT_OK) {
            logcore_atomic_int_fetch_add(&w->ok_count, 1);
        } else {
            logcore_atomic_int_fetch_add(&w->filtered_count, 1);
        }
    }
    return 0;
}

static DWORD WINAPI level_set_worker(void *arg) {
    LevelSetter *w = (LevelSetter *)arg;
    for (int i = 0; i < LEVEL_TOGGLES; i++) {
        const LogLevel level = (i % 2 == 0) ? LOG_LEVEL_TRACE : LOG_LEVEL_FATAL;
        if (logcore_logger_set_level(w->logger, level) != LOG_STATUS_OK) {
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
    }
    return 0;
}

static DWORD WINAPI level_get_worker(void *arg) {
    LevelGetter *w = (LevelGetter *)arg;
    for (int i = 0; i < LEVEL_TOGGLES; i++) {
        LogLevel level = LOG_LEVEL_INFO;
        if (logcore_logger_get_level(w->logger, &level) != LOG_STATUS_OK) {
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
        if (level < LOG_LEVEL_TRACE || level > LOG_LEVEL_FATAL) {
            logcore_atomic_int_fetch_add(&w->invalid_level, 1);
            break;
        }
    }
    return 0;
}
#else
static void *level_log_worker(void *arg) {
    LevelLogWorker *w = (LevelLogWorker *)arg;
    for (int i = 0; i < LEVEL_MSGS_PER_THREAD; i++) {
        LogResult result = LOG_RESULT_NOT_EXECUTED;
        const LogStatus st = logcore_logger_log(w->logger, LOG_LEVEL_INFO, &result, NULL,
                                                "lvl-%d-%d", w->thread_index, i);
        if (st != LOG_STATUS_OK || (result != LOG_RESULT_OK && result != LOG_RESULT_FILTERED)) {
            logcore_atomic_int_store(&w->last_status, (int)((result << 16) | (st & 0xFFFF)));
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
        if (result == LOG_RESULT_OK) {
            logcore_atomic_int_fetch_add(&w->ok_count, 1);
        } else {
            logcore_atomic_int_fetch_add(&w->filtered_count, 1);
        }
    }
    return NULL;
}

static void *level_set_worker(void *arg) {
    LevelSetter *w = (LevelSetter *)arg;
    for (int i = 0; i < LEVEL_TOGGLES; i++) {
        const LogLevel level = (i % 2 == 0) ? LOG_LEVEL_TRACE : LOG_LEVEL_FATAL;
        if (logcore_logger_set_level(w->logger, level) != LOG_STATUS_OK) {
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
    }
    return NULL;
}

static void *level_get_worker(void *arg) {
    LevelGetter *w = (LevelGetter *)arg;
    for (int i = 0; i < LEVEL_TOGGLES; i++) {
        LogLevel level = LOG_LEVEL_INFO;
        if (logcore_logger_get_level(w->logger, &level) != LOG_STATUS_OK) {
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
        if (level < LOG_LEVEL_TRACE || level > LOG_LEVEL_FATAL) {
            logcore_atomic_int_fetch_add(&w->invalid_level, 1);
            break;
        }
    }
    return NULL;
}
#endif

static void test_concurrent_set_level_while_logging(void) {
    set_fixed_time();
    Logger *logger = NULL;
    Sink *sink = NULL;
    CountSink cs;
    logcore_atomic_int_init(&cs.write_calls, 0);
    logcore_atomic_int_init(&cs.malformed, 0);

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(count_write, NULL, NULL, &cs, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_level(logger, LOG_LEVEL_TRACE));

    LevelLogWorker loggers[LEVEL_THREADS];
    for (int i = 0; i < LEVEL_THREADS; i++) {
        loggers[i].logger = logger;
        loggers[i].thread_index = i;
        logcore_atomic_int_init(&loggers[i].failures, 0);
        logcore_atomic_int_init(&loggers[i].last_status, (int)(((LOG_RESULT_OK & 0xFFFF) << 16) | (LOG_STATUS_OK & 0xFFFF)));
        logcore_atomic_int_init(&loggers[i].ok_count, 0);
        logcore_atomic_int_init(&loggers[i].filtered_count, 0);
    }
    LevelSetter setter = {0};
    setter.logger = logger;
    logcore_atomic_int_init(&setter.failures, 0);
    LevelGetter getter = {0};
    getter.logger = logger;
    logcore_atomic_int_init(&getter.failures, 0);
    logcore_atomic_int_init(&getter.invalid_level, 0);

#if defined(_WIN32)
    HANDLE threads[LEVEL_THREADS + 2];
    for (int i = 0; i < LEVEL_THREADS; i++) {
        threads[i] = CreateThread(NULL, 0, level_log_worker, &loggers[i], 0, NULL);
        TEST_ASSERT_NOT_NULL(threads[i]);
    }
    threads[LEVEL_THREADS] = CreateThread(NULL, 0, level_set_worker, &setter, 0, NULL);
    TEST_ASSERT_NOT_NULL(threads[LEVEL_THREADS]);
    threads[LEVEL_THREADS + 1] = CreateThread(NULL, 0, level_get_worker, &getter, 0, NULL);
    TEST_ASSERT_NOT_NULL(threads[LEVEL_THREADS + 1]);
    for (int i = 0; i < LEVEL_THREADS + 2; i++) {
        TEST_ASSERT_EQUAL_UINT(WAIT_OBJECT_0, (unsigned int)WaitForSingleObject(threads[i], INFINITE));
        TEST_ASSERT_TRUE(CloseHandle(threads[i]));
    }
#else
    pthread_t threads[LEVEL_THREADS + 2];
    for (int i = 0; i < LEVEL_THREADS; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[i], NULL, level_log_worker, &loggers[i]));
    }
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[LEVEL_THREADS], NULL, level_set_worker, &setter));
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[LEVEL_THREADS + 1], NULL, level_get_worker, &getter));
    for (int i = 0; i < LEVEL_THREADS + 2; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_join(threads[i], NULL));
    }
#endif

    int total_ok = 0;
    int total_filtered = 0;
    for (int i = 0; i < LEVEL_THREADS; i++) {
        const int packed = logcore_atomic_int_load(&loggers[i].last_status);
        const int st = packed & 0xFFFF;
        const int res = (packed >> 16) & 0xFFFF;
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&loggers[i].failures), "log worker failure");
        TEST_ASSERT_EQUAL_INT_MESSAGE((int)LOG_STATUS_OK, st, "log worker status");
        TEST_ASSERT_TRUE_MESSAGE(res == (int)LOG_RESULT_OK || res == (int)LOG_RESULT_FILTERED, "log worker result");
        total_ok += logcore_atomic_int_load(&loggers[i].ok_count);
        total_filtered += logcore_atomic_int_load(&loggers[i].filtered_count);
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&setter.failures), "setter failure");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&getter.failures), "getter failure");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&getter.invalid_level), "getter observed invalid level");
    TEST_ASSERT_EQUAL_INT(0, logcore_atomic_int_load(&cs.malformed));
    TEST_ASSERT_EQUAL_INT(LEVEL_THREADS * LEVEL_MSGS_PER_THREAD, total_ok + total_filtered);
    TEST_ASSERT_EQUAL_INT(total_ok, logcore_atomic_int_load(&cs.write_calls));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&logger));
}

#define RESERVE_THREADS 8
#define RESERVE_ITERS 30
#define RESERVE_PATH "logcore_rnf015_reserve.tmp"

typedef struct {
    const char *path;
    LogStatus status;
    Sink *sink;
} ReserveWorker;

#if defined(_WIN32)
static DWORD WINAPI reserve_worker(void *arg) {
    ReserveWorker *w = (ReserveWorker *)arg;
    w->sink = NULL;
    w->status = logcore_file_sink_create(w->path, true, &w->sink);
    return 0;
}
#else
static void *reserve_worker(void *arg) {
    ReserveWorker *w = (ReserveWorker *)arg;
    w->sink = NULL;
    w->status = logcore_file_sink_create(w->path, true, &w->sink);
    return NULL;
}
#endif

static void test_concurrent_file_sink_reserve_same_path(void) {
    for (int iter = 0; iter < RESERVE_ITERS; iter++) {
        (void)remove(RESERVE_PATH);

        ReserveWorker workers[RESERVE_THREADS];
        for (int i = 0; i < RESERVE_THREADS; i++) {
            workers[i].path = RESERVE_PATH;
            workers[i].status = LOG_STATUS_INTERNAL_ERROR;
            workers[i].sink = NULL;
        }

#if defined(_WIN32)
        HANDLE threads[RESERVE_THREADS];
        for (int i = 0; i < RESERVE_THREADS; i++) {
            threads[i] = CreateThread(NULL, 0, reserve_worker, &workers[i], 0, NULL);
            TEST_ASSERT_NOT_NULL(threads[i]);
        }
        for (int i = 0; i < RESERVE_THREADS; i++) {
            TEST_ASSERT_EQUAL_UINT(WAIT_OBJECT_0, (unsigned int)WaitForSingleObject(threads[i], INFINITE));
            TEST_ASSERT_TRUE(CloseHandle(threads[i]));
        }
#else
        pthread_t threads[RESERVE_THREADS];
        for (int i = 0; i < RESERVE_THREADS; i++) {
            TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[i], NULL, reserve_worker, &workers[i]));
        }
        for (int i = 0; i < RESERVE_THREADS; i++) {
            TEST_ASSERT_EQUAL_INT(0, pthread_join(threads[i], NULL));
        }
#endif

        int ok_count = 0;
        int conflict_count = 0;
        Sink *winner = NULL;
        for (int i = 0; i < RESERVE_THREADS; i++) {
            if (workers[i].status == LOG_STATUS_OK) {
                ok_count++;
                TEST_ASSERT_NOT_NULL_MESSAGE(workers[i].sink, "winner sink must be published");
                winner = workers[i].sink;
            } else if (workers[i].status == LOG_STATUS_NOT_APPLICABLE) {
                conflict_count++;
                TEST_ASSERT_NULL_MESSAGE(workers[i].sink, "conflicting create must keep out_sink NULL");
            } else {
                char msg[96];
                (void)snprintf(msg, sizeof(msg), "unexpected status=%d iter=%d worker=%d", (int)workers[i].status, iter, i);
                TEST_FAIL_MESSAGE(msg);
            }
        }
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, ok_count, "exactly one create must reserve the path");
        TEST_ASSERT_EQUAL_INT_MESSAGE(RESERVE_THREADS - 1, conflict_count, "others must report NOT_APPLICABLE");
        TEST_ASSERT_NOT_NULL(winner);
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_file_sink_destroy(&winner));
        TEST_ASSERT_NULL(winner);
        (void)remove(RESERVE_PATH);
    }

    /* Reservation must be released after completed destroy. */
    (void)remove(RESERVE_PATH);
    Sink *sink = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_file_sink_create(RESERVE_PATH, true, &sink));
    TEST_ASSERT_NOT_NULL(sink);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_file_sink_destroy(&sink));
    TEST_ASSERT_NULL(sink);
    (void)remove(RESERVE_PATH);
}

#define ADD_SINK_THREADS 8
#define ADD_SINK_MSGS 10

typedef struct {
    Logger *logger;
    CountSink cs;
    Sink *sink;
    LogStatus create_status;
    LogStatus add_status;
} AddSinkWorker;

#if defined(_WIN32)
static DWORD WINAPI add_sink_worker(void *arg) {
    AddSinkWorker *w = (AddSinkWorker *)arg;
    logcore_atomic_int_init(&w->cs.write_calls, 0);
    logcore_atomic_int_init(&w->cs.malformed, 0);
    w->sink = NULL;
    w->create_status = logcore_custom_sink_create(count_write, NULL, NULL, &w->cs, &w->sink);
    if (w->create_status != LOG_STATUS_OK) {
        w->add_status = LOG_STATUS_NOT_APPLICABLE;
        return 0;
    }
    w->add_status = logcore_logger_add_sink(w->logger, &w->sink);
    return 0;
}
#else
static void *add_sink_worker(void *arg) {
    AddSinkWorker *w = (AddSinkWorker *)arg;
    logcore_atomic_int_init(&w->cs.write_calls, 0);
    logcore_atomic_int_init(&w->cs.malformed, 0);
    w->sink = NULL;
    w->create_status = logcore_custom_sink_create(count_write, NULL, NULL, &w->cs, &w->sink);
    if (w->create_status != LOG_STATUS_OK) {
        w->add_status = LOG_STATUS_NOT_APPLICABLE;
        return NULL;
    }
    w->add_status = logcore_logger_add_sink(w->logger, &w->sink);
    return NULL;
}
#endif

static void test_concurrent_add_sinks_same_logger(void) {
    set_fixed_time();
    Logger *logger = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));

    AddSinkWorker workers[ADD_SINK_THREADS];
    for (int i = 0; i < ADD_SINK_THREADS; i++) {
        workers[i].logger = logger;
        workers[i].sink = NULL;
        workers[i].create_status = LOG_STATUS_INTERNAL_ERROR;
        workers[i].add_status = LOG_STATUS_INTERNAL_ERROR;
    }

#if defined(_WIN32)
    HANDLE threads[ADD_SINK_THREADS];
    for (int i = 0; i < ADD_SINK_THREADS; i++) {
        threads[i] = CreateThread(NULL, 0, add_sink_worker, &workers[i], 0, NULL);
        TEST_ASSERT_NOT_NULL(threads[i]);
    }
    for (int i = 0; i < ADD_SINK_THREADS; i++) {
        TEST_ASSERT_EQUAL_UINT(WAIT_OBJECT_0, (unsigned int)WaitForSingleObject(threads[i], INFINITE));
        TEST_ASSERT_TRUE(CloseHandle(threads[i]));
    }
#else
    pthread_t threads[ADD_SINK_THREADS];
    for (int i = 0; i < ADD_SINK_THREADS; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[i], NULL, add_sink_worker, &workers[i]));
    }
    for (int i = 0; i < ADD_SINK_THREADS; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_join(threads[i], NULL));
    }
#endif

    for (int i = 0; i < ADD_SINK_THREADS; i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(LOG_STATUS_OK, workers[i].create_status, "create sink failed");
        TEST_ASSERT_EQUAL_INT_MESSAGE(LOG_STATUS_OK, workers[i].add_status, "add_sink failed");
        TEST_ASSERT_NULL_MESSAGE(workers[i].sink, "sink pointer must be NULL after transfer");
    }

    size_t count = 0;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_sink_count(logger, &count));
    TEST_ASSERT_EQUAL_UINT((unsigned int)ADD_SINK_THREADS, (unsigned int)count);

    for (int i = 0; i < ADD_SINK_MSGS; i++) {
        LogResult result = LOG_RESULT_NOT_EXECUTED;
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_log(logger, LOG_LEVEL_INFO, &result, NULL, "add-%d", i));
        TEST_ASSERT_EQUAL_INT(LOG_RESULT_OK, result);
    }

    for (int i = 0; i < ADD_SINK_THREADS; i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&workers[i].cs.malformed), "sink saw malformed record");
        TEST_ASSERT_EQUAL_INT_MESSAGE(ADD_SINK_MSGS, logcore_atomic_int_load(&workers[i].cs.write_calls), "sink missing writes");
    }

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&logger));
}

#define INDEP_LOGGERS 2
#define INDEP_THREADS_PER_LOGGER 2

static void test_concurrent_independent_loggers_isolated(void) {
    set_fixed_time();
    Logger *loggers[INDEP_LOGGERS];
    Sink *sinks[INDEP_LOGGERS];
    CountSink counters[INDEP_LOGGERS];

    for (int i = 0; i < INDEP_LOGGERS; i++) {
        loggers[i] = NULL;
        sinks[i] = NULL;
        logcore_atomic_int_init(&counters[i].write_calls, 0);
        logcore_atomic_int_init(&counters[i].malformed, 0);
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&loggers[i]));
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(count_write, NULL, NULL, &counters[i], &sinks[i]));
        TEST_ASSERT_NOT_NULL_MESSAGE(sinks[i], "independent logger sink must be created");
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(loggers[i], &sinks[i]));
    }

    LogWorker workers[INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER];
    for (int l = 0; l < INDEP_LOGGERS; l++) {
        for (int t = 0; t < INDEP_THREADS_PER_LOGGER; t++) {
            const int idx = (l * INDEP_THREADS_PER_LOGGER) + t;
            workers[idx].logger = loggers[l];
            workers[idx].thread_index = (l * 10) + t;
            logcore_atomic_int_init(&workers[idx].failures, 0);
            logcore_atomic_int_init(&workers[idx].last_status, (int)(((LOG_RESULT_OK & 0xFFFF) << 16) | (LOG_STATUS_OK & 0xFFFF)));
        }
    }

#if defined(_WIN32)
    HANDLE threads[INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER];
    for (int i = 0; i < INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER; i++) {
        threads[i] = CreateThread(NULL, 0, log_worker, &workers[i], 0, NULL);
        TEST_ASSERT_NOT_NULL(threads[i]);
    }
    for (int i = 0; i < INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER; i++) {
        TEST_ASSERT_EQUAL_UINT(WAIT_OBJECT_0, (unsigned int)WaitForSingleObject(threads[i], INFINITE));
        TEST_ASSERT_TRUE(CloseHandle(threads[i]));
    }
#else
    pthread_t threads[INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER];
    for (int i = 0; i < INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[i], NULL, log_worker, &workers[i]));
    }
    for (int i = 0; i < INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_join(threads[i], NULL));
    }
#endif

    for (int i = 0; i < INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER; i++) {
        const int packed = logcore_atomic_int_load(&workers[i].last_status);
        const int st = packed & 0xFFFF;
        const int res = (packed >> 16) & 0xFFFF;
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&workers[i].failures), "independent logger worker failed");
        TEST_ASSERT_EQUAL_INT_MESSAGE((int)LOG_STATUS_OK, st, "independent logger worker status");
        TEST_ASSERT_EQUAL_INT_MESSAGE((int)LOG_RESULT_OK, res, "independent logger worker result");
    }

    for (int i = 0; i < INDEP_LOGGERS; i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&counters[i].malformed), "independent logger sink malformed");
        TEST_ASSERT_EQUAL_INT_MESSAGE(INDEP_THREADS_PER_LOGGER * CONC_MSGS_PER_THREAD,
                                      logcore_atomic_int_load(&counters[i].write_calls),
                                      "independent logger sink write count mismatch");
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&loggers[i]));
    }
}

#define CONSOLE_CAPTURE_PATH "logcore_rnf015_console_capture.tmp"

static int count_occurrences(const char *haystack, const char *needle) {
    int count = 0;
    const char *p = haystack;
    while ((p = strstr(p, needle)) != NULL) {
        count++;
        p += strlen(needle);
    }
    return count;
}

static void test_concurrent_console_sinks_no_interleaved_records(void) {
    set_fixed_time();

    Logger *loggers[INDEP_LOGGERS];
    Sink *console_sinks[INDEP_LOGGERS];
    for (int i = 0; i < INDEP_LOGGERS; i++) {
        loggers[i] = NULL;
        console_sinks[i] = NULL;
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&loggers[i]));
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_console_sink_create(&console_sinks[i]));
        TEST_ASSERT_NOT_NULL_MESSAGE(console_sinks[i], "console sink must be created");
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(loggers[i], &console_sinks[i]));
    }

    /* Redirect stdout (fd 1) to a capture file to observe console sink output. */
    remove(CONSOLE_CAPTURE_PATH);
    fflush(stdout);
#if defined(_WIN32)
    int saved_stdout = _dup(1);
    int capture_fd = _open(CONSOLE_CAPTURE_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    TEST_ASSERT_TRUE(capture_fd >= 0);
    TEST_ASSERT_TRUE(_dup2(capture_fd, 1) >= 0);
#else
    int saved_stdout = dup(1);
    int capture_fd = open(CONSOLE_CAPTURE_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    TEST_ASSERT_TRUE(capture_fd >= 0);
    TEST_ASSERT_TRUE(dup2(capture_fd, 1) >= 0);
#endif

    LogWorker workers[INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER];
    for (int l = 0; l < INDEP_LOGGERS; l++) {
        for (int t = 0; t < INDEP_THREADS_PER_LOGGER; t++) {
            const int idx = (l * INDEP_THREADS_PER_LOGGER) + t;
            workers[idx].logger = loggers[l];
            workers[idx].thread_index = (l * 10) + t;
            logcore_atomic_int_init(&workers[idx].failures, 0);
            logcore_atomic_int_init(&workers[idx].last_status, (int)(((LOG_RESULT_OK & 0xFFFF) << 16) | (LOG_STATUS_OK & 0xFFFF)));
        }
    }

#if defined(_WIN32)
    HANDLE threads[INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER];
    for (int i = 0; i < INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER; i++) {
        threads[i] = CreateThread(NULL, 0, log_worker, &workers[i], 0, NULL);
        TEST_ASSERT_NOT_NULL(threads[i]);
    }
    for (int i = 0; i < INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER; i++) {
        TEST_ASSERT_EQUAL_UINT(WAIT_OBJECT_0, (unsigned int)WaitForSingleObject(threads[i], INFINITE));
        TEST_ASSERT_TRUE(CloseHandle(threads[i]));
    }
#else
    pthread_t threads[INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER];
    for (int i = 0; i < INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[i], NULL, log_worker, &workers[i]));
    }
    for (int i = 0; i < INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_join(threads[i], NULL));
    }
#endif

    for (int i = 0; i < INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER; i++) {
        const int packed = logcore_atomic_int_load(&workers[i].last_status);
        const int st = packed & 0xFFFF;
        const int res = (packed >> 16) & 0xFFFF;
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&workers[i].failures), "console sink worker failed");
        TEST_ASSERT_EQUAL_INT_MESSAGE((int)LOG_STATUS_OK, st, "console sink worker status");
        TEST_ASSERT_EQUAL_INT_MESSAGE((int)LOG_RESULT_OK, res, "console sink worker result");
    }

    /* Flush the capture stream to the file and restore stdout. */
    fflush(stdout);
#if defined(_WIN32)
    TEST_ASSERT_TRUE(_dup2(saved_stdout, 1) >= 0);
    _close(capture_fd);
    _close(saved_stdout);
#else
    dup2(saved_stdout, 1);
    close(capture_fd);
    close(saved_stdout);
#endif

    for (int i = 0; i < INDEP_LOGGERS; i++) {
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&loggers[i]));
    }

    FILE *capture = fopen(CONSOLE_CAPTURE_PATH, "r");
    TEST_ASSERT_NOT_NULL_MESSAGE(capture, "console capture file must exist");
    if (capture != NULL) {
        char line[256];
        int count = 0;
        while (fgets(line, sizeof(line), capture) != NULL) {
            count++;
            size_t len = strlen(line);
            TEST_ASSERT_TRUE_MESSAGE(len > 0U && line[len - 1U] == '\n', "record line must end with newline");
            TEST_ASSERT_EQUAL_INT_MESSAGE(1, count_occurrences(line, " [INFO] "), "record line must contain exactly one INFO tag");
        }
        TEST_ASSERT_EQUAL_INT_MESSAGE(INDEP_LOGGERS * INDEP_THREADS_PER_LOGGER * CONC_MSGS_PER_THREAD, count, "unexpected number of records in captured console output");
        fclose(capture);
    }
    remove(CONSOLE_CAPTURE_PATH);
}

#define MIXED_THREADS 2
#define MIXED_MSGS_PER_THREAD 200
#define MIXED_TOGGLES 600

typedef struct {
    Logger *logger;
    logcore_atomic_int_t failures;
} MixedSetter;

#if defined(_WIN32)
static DWORD WINAPI mixed_set_worker(void *arg) {
    MixedSetter *w = (MixedSetter *)arg;
    for (int i = 0; i < MIXED_TOGGLES; i++) {
        const LogLevel level = (i % 2 == 0) ? LOG_LEVEL_TRACE : LOG_LEVEL_INFO;
        if (logcore_logger_set_level(w->logger, level) != LOG_STATUS_OK) {
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
    }
    return 0;
}
#else
static void *mixed_set_worker(void *arg) {
    MixedSetter *w = (MixedSetter *)arg;
    for (int i = 0; i < MIXED_TOGGLES; i++) {
        const LogLevel level = (i % 2 == 0) ? LOG_LEVEL_TRACE : LOG_LEVEL_INFO;
        if (logcore_logger_set_level(w->logger, level) != LOG_STATUS_OK) {
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
    }
    return NULL;
}
#endif

typedef struct {
    Logger *logger;
    logcore_atomic_int_t failures;
    logcore_atomic_int_t invalid_level;
} MixedGetter;

#if defined(_WIN32)
static DWORD WINAPI mixed_get_worker(void *arg) {
    MixedGetter *w = (MixedGetter *)arg;
    for (int i = 0; i < MIXED_TOGGLES; i++) {
        LogLevel level = LOG_LEVEL_INFO;
        if (logcore_logger_get_level(w->logger, &level) != LOG_STATUS_OK) {
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
        if (level < LOG_LEVEL_TRACE || level > LOG_LEVEL_FATAL) {
            logcore_atomic_int_fetch_add(&w->invalid_level, 1);
            break;
        }
    }
    return 0;
}
#else
static void *mixed_get_worker(void *arg) {
    MixedGetter *w = (MixedGetter *)arg;
    for (int i = 0; i < MIXED_TOGGLES; i++) {
        LogLevel level = LOG_LEVEL_INFO;
        if (logcore_logger_get_level(w->logger, &level) != LOG_STATUS_OK) {
            logcore_atomic_int_fetch_add(&w->failures, 1);
            break;
        }
        if (level < LOG_LEVEL_TRACE || level > LOG_LEVEL_FATAL) {
            logcore_atomic_int_fetch_add(&w->invalid_level, 1);
            break;
        }
    }
    return NULL;
}
#endif

static void test_logger_lifecycle_states_and_operations_after_destroy(void) {
    set_fixed_time();
    Logger *logger = NULL;
    bool is_active = false;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_is_active(logger, &is_active));
    TEST_ASSERT_TRUE_MESSAGE(is_active, "new logger must be active");
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&logger));
    TEST_ASSERT_NULL_MESSAGE(logger, "destroy must clear the logger pointer");

    LogResult result = LOG_RESULT_NOT_EXECUTED;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_log(NULL, LOG_LEVEL_INFO, &result, NULL, "after-destroy"));
    LogLevel level = LOG_LEVEL_INFO;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_set_level(NULL, LOG_LEVEL_INFO));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_get_level(NULL, &level));
    bool active = false;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_is_active(NULL, &active));
    Sink *sink = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_add_sink(NULL, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT, logcore_logger_destroy(NULL));
}

static void test_concurrent_mixed_operations_on_same_logger(void) {
    set_fixed_time();
    Logger *logger = NULL;
    Sink *sink = NULL;
    CountSink cs;
    logcore_atomic_int_init(&cs.write_calls, 0);
    logcore_atomic_int_init(&cs.malformed, 0);

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(count_write, NULL, NULL, &cs, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_level(logger, LOG_LEVEL_TRACE));

    LogWorker workers[MIXED_THREADS];
    for (int i = 0; i < MIXED_THREADS; i++) {
        workers[i].logger = logger;
        workers[i].thread_index = i;
        logcore_atomic_int_init(&workers[i].failures, 0);
        logcore_atomic_int_init(&workers[i].last_status, (int)(((LOG_RESULT_OK & 0xFFFF) << 16) | (LOG_STATUS_OK & 0xFFFF)));
    }
    MixedSetter setter = {logger, 0};
    logcore_atomic_int_init(&setter.failures, 0);
    MixedGetter getter = {logger, 0, 0};
    logcore_atomic_int_init(&getter.failures, 0);
    logcore_atomic_int_init(&getter.invalid_level, 0);

#if defined(_WIN32)
    HANDLE threads[MIXED_THREADS + 2];
    for (int i = 0; i < MIXED_THREADS; i++) {
        threads[i] = CreateThread(NULL, 0, log_worker, &workers[i], 0, NULL);
        TEST_ASSERT_NOT_NULL(threads[i]);
    }
    threads[MIXED_THREADS] = CreateThread(NULL, 0, mixed_set_worker, &setter, 0, NULL);
    TEST_ASSERT_NOT_NULL(threads[MIXED_THREADS]);
    threads[MIXED_THREADS + 1] = CreateThread(NULL, 0, mixed_get_worker, &getter, 0, NULL);
    TEST_ASSERT_NOT_NULL(threads[MIXED_THREADS + 1]);
    for (int i = 0; i < MIXED_THREADS + 2; i++) {
        TEST_ASSERT_EQUAL_UINT(WAIT_OBJECT_0, (unsigned int)WaitForSingleObject(threads[i], INFINITE));
        TEST_ASSERT_TRUE(CloseHandle(threads[i]));
    }
#else
    pthread_t threads[MIXED_THREADS + 2];
    for (int i = 0; i < MIXED_THREADS; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[i], NULL, log_worker, &workers[i]));
    }
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[MIXED_THREADS], NULL, mixed_set_worker, &setter));
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[MIXED_THREADS + 1], NULL, mixed_get_worker, &getter));
    for (int i = 0; i < MIXED_THREADS + 2; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_join(threads[i], NULL));
    }
#endif

    for (int i = 0; i < MIXED_THREADS; i++) {
        const int packed = logcore_atomic_int_load(&workers[i].last_status);
        const int st = packed & 0xFFFF;
        const int res = (packed >> 16) & 0xFFFF;
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&workers[i].failures), "mixed worker failed");
        TEST_ASSERT_EQUAL_INT_MESSAGE((int)LOG_STATUS_OK, st, "mixed worker status");
        TEST_ASSERT_EQUAL_INT_MESSAGE((int)LOG_RESULT_OK, res, "mixed worker result");
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&setter.failures), "mixed setter failed");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&getter.failures), "mixed getter failed");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&getter.invalid_level), "mixed getter observed invalid level");

    int expected_records = MIXED_THREADS * MIXED_MSGS_PER_THREAD;
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, logcore_atomic_int_load(&cs.malformed), "sink saw malformed record");
    TEST_ASSERT_EQUAL_INT_MESSAGE(expected_records, logcore_atomic_int_load(&cs.write_calls), "sink write count mismatch");

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&logger));
}

static logcore_atomic_int_t g_sink_destroy_entered;
static logcore_atomic_int_t g_sink_destroy_release;

static void blocking_sink_destroy(void *user_data) {
    (void)user_data;
    logcore_atomic_int_store(&g_sink_destroy_entered, 1);
    while (!logcore_atomic_int_load(&g_sink_destroy_release)) {
        /* spin until the test releases the destroy callback */
    }
}

static int wait_for_flag(const logcore_atomic_int_t *flag) {
    for (int i = 0; i < 5000000; i++) {
        if (logcore_atomic_int_load(flag) != 0) {
            return 1;
        }
        if ((i % 1024) == 0) {
#if defined(_WIN32)
            Sleep(0);
#else
            struct timespec ts;
            ts.tv_sec = 0;
            ts.tv_nsec = 1000000L; /* 1 ms */
            (void)nanosleep(&ts, NULL);
#endif
        }
    }
    return 0;
}

#if defined(_WIN32)
static DWORD WINAPI destroy_thread_main(void *arg) {
    Logger **logger_arg = (Logger **)arg;
    (void)logcore_logger_destroy(logger_arg);
    return 0;
}
#else
static void *destroy_thread_main(void *arg) {
    Logger **logger_arg = (Logger **)arg;
    (void)logcore_logger_destroy(logger_arg);
    return NULL;
}
#endif

static void test_logger_destroy_window_rejects_new_operations(void) {
    set_fixed_time();
    Logger *logger = NULL;
    Sink *sink = NULL;
    Sink *second_sink = NULL;

    logcore_atomic_int_init(&g_sink_destroy_entered, 0);
    logcore_atomic_int_init(&g_sink_destroy_release, 0);

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(count_write, NULL, blocking_sink_destroy, NULL, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(count_write, NULL, NULL, NULL, &second_sink));

#if defined(_WIN32)
    HANDLE destroy_threads[1];
    destroy_threads[0] = CreateThread(NULL, 0, destroy_thread_main, &logger, 0, NULL);
    TEST_ASSERT_NOT_NULL(destroy_threads[0]);
#else
    pthread_t destroy_threads[1];
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&destroy_threads[0], NULL, destroy_thread_main, &logger));
#endif
    TEST_ASSERT_EQUAL_INT(1, wait_for_flag(&g_sink_destroy_entered));

    /* The logger is DESTROYING (blocked in the owned sink destroy), so new
     * operations must be rejected with NOT_APPLICABLE / INVALID_STATE. */
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_log(logger, LOG_LEVEL_INFO, &result, NULL, "during-destroy"));
    TEST_ASSERT_EQUAL_INT((int)LOG_RESULT_INVALID_STATE, result);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_NOT_APPLICABLE, logcore_logger_set_level(logger, LOG_LEVEL_INFO));
    LogLevel level = LOG_LEVEL_INFO;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_NOT_APPLICABLE, logcore_logger_get_level(logger, &level));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_NOT_APPLICABLE, logcore_logger_add_sink(logger, &second_sink));

    logcore_atomic_int_store(&g_sink_destroy_release, 1);
#if defined(_WIN32)
    TEST_ASSERT_EQUAL_UINT(WAIT_OBJECT_0, (unsigned int)WaitForSingleObject(destroy_threads[0], INFINITE));
    TEST_ASSERT_TRUE(CloseHandle(destroy_threads[0]));
#else
    for (int i = 0; i < 1; i++) {
        TEST_ASSERT_EQUAL_INT(0, pthread_join(destroy_threads[i], NULL));
    }
#endif
    TEST_ASSERT_NULL_MESSAGE(logger, "destroy must clear the logger pointer");
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_destroy(&second_sink));
}

typedef struct {
    int trylock_calls;
    int busy_limit;
} TrylockHookCtx;

static LogCoreTestMutexHookResult trylock_busy_then_delegate(logcore_platform_mutex_t *mutex, LogStatus *out_status, void *user_data) {
    (void)mutex;
    TrylockHookCtx *ctx = (TrylockHookCtx *)user_data;
    ctx->trylock_calls++;
    if (ctx->trylock_calls <= ctx->busy_limit) {
        *out_status = LOG_STATUS_NOT_APPLICABLE;
        return LOGCORE_TEST_MUTEX_HOOK_OVERRIDE;
    }
    return LOGCORE_TEST_MUTEX_HOOK_DELEGATE;
}

static void test_logger_lock_retries_on_mutex_trylock_contention(void) {
    Logger *logger = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));

    TrylockHookCtx ctx = {0, 3};
    LogCoreTestPlatformHooks hooks = {0};
    hooks.mutex_trylock = trylock_busy_then_delegate;
    hooks.user_data = &ctx;
    TEST_ASSERT_TRUE(logcore_test_set_platform_hooks(&hooks));

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_set_level(logger, LOG_LEVEL_DEBUG));
    TEST_ASSERT_TRUE_MESSAGE(ctx.trylock_calls >= 4, "trylock hook should have been called for retries plus final acquire");
    logcore_test_reset_platform_hooks();

    LogLevel level = LOG_LEVEL_INFO;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_get_level(logger, &level));
    TEST_ASSERT_EQUAL_INT((int)LOG_LEVEL_DEBUG, (int)level);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_destroy(&logger));
}

typedef struct {
    logcore_atomic_int_t trylock_calls;
    logcore_atomic_int_t spinning;
} InterruptHookCtx;

static LogCoreTestMutexHookResult trylock_busy_signal(logcore_platform_mutex_t *mutex, LogStatus *out_status, void *user_data) {
    (void)mutex;
    InterruptHookCtx *ctx = (InterruptHookCtx *)user_data;
    logcore_atomic_int_fetch_add(&ctx->trylock_calls, 1);
    logcore_atomic_int_store(&ctx->spinning, 1);
    *out_status = LOG_STATUS_NOT_APPLICABLE;
    return LOGCORE_TEST_MUTEX_HOOK_OVERRIDE;
}

typedef struct {
    Logger *logger;
    LogStatus status;
} SetLevelThreadArg;

#if defined(_WIN32)
static DWORD WINAPI set_level_thread_main(void *arg) {
    SetLevelThreadArg *a = (SetLevelThreadArg *)arg;
    a->status = logcore_logger_set_level(a->logger, LOG_LEVEL_WARN);
    return 0;
}
#else
static void *set_level_thread_main(void *arg) {
    SetLevelThreadArg *a = (SetLevelThreadArg *)arg;
    a->status = logcore_logger_set_level(a->logger, LOG_LEVEL_WARN);
    return NULL;
}
#endif

static void test_logger_lock_wait_interrupted_when_destroying(void) {
    Logger *logger = NULL;
    Sink *sink = NULL;
    logcore_atomic_int_init(&g_sink_destroy_entered, 0);
    logcore_atomic_int_init(&g_sink_destroy_release, 0);

    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_custom_sink_create(count_write, NULL, blocking_sink_destroy, NULL, &sink));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_add_sink(logger, &sink));

    /* Make trylock report busy so lock() enters the retry/wait loop while ACTIVE. */
    InterruptHookCtx ctx;
    logcore_atomic_int_init(&ctx.trylock_calls, 0);
    logcore_atomic_int_init(&ctx.spinning, 0);
    LogCoreTestPlatformHooks hooks = {0};
    hooks.mutex_trylock = trylock_busy_signal;
    hooks.user_data = &ctx;
    TEST_ASSERT_TRUE(logcore_test_set_platform_hooks(&hooks));

    SetLevelThreadArg arg = {logger, LOG_STATUS_INTERNAL_ERROR};
#if defined(_WIN32)
    HANDLE setter_thread = CreateThread(NULL, 0, set_level_thread_main, &arg, 0, NULL);
    TEST_ASSERT_NOT_NULL(setter_thread);
#else
    pthread_t setter_thread;
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&setter_thread, NULL, set_level_thread_main, &arg));
#endif
    TEST_ASSERT_EQUAL_INT(1, wait_for_flag(&ctx.spinning));

    /* While setter is spinning on trylock, move logger to DESTROYING (blocked in sink destroy). */
#if defined(_WIN32)
    HANDLE destroy_thread = CreateThread(NULL, 0, destroy_thread_main, &logger, 0, NULL);
    TEST_ASSERT_NOT_NULL(destroy_thread);
#else
    pthread_t destroy_thread;
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&destroy_thread, NULL, destroy_thread_main, &logger));
#endif
    TEST_ASSERT_EQUAL_INT(1, wait_for_flag(&g_sink_destroy_entered));

    /* Setter must observe DESTROYING and exit the wait loop. */
#if defined(_WIN32)
    TEST_ASSERT_EQUAL_UINT(WAIT_OBJECT_0, (unsigned int)WaitForSingleObject(setter_thread, INFINITE));
    TEST_ASSERT_TRUE(CloseHandle(setter_thread));
#else
    TEST_ASSERT_EQUAL_INT(0, pthread_join(setter_thread, NULL));
#endif
    logcore_test_reset_platform_hooks();

    TEST_ASSERT_EQUAL_INT_MESSAGE((int)LOG_STATUS_NOT_APPLICABLE, (int)arg.status,
                                  "set_level should be interrupted when logger is DESTROYING");
    TEST_ASSERT_TRUE_MESSAGE(logcore_atomic_int_load(&ctx.trylock_calls) >= 1, "trylock hook should have been called");

    logcore_atomic_int_store(&g_sink_destroy_release, 1);
#if defined(_WIN32)
    TEST_ASSERT_EQUAL_UINT(WAIT_OBJECT_0, (unsigned int)WaitForSingleObject(destroy_thread, INFINITE));
    TEST_ASSERT_TRUE(CloseHandle(destroy_thread));
#else
    TEST_ASSERT_EQUAL_INT(0, pthread_join(destroy_thread, NULL));
#endif
    TEST_ASSERT_NULL(logger);
}

typedef struct {
    int unlock_calls;
} UnlockHookCtx;

static LogCoreTestMutexHookResult unlock_fail_override(logcore_platform_mutex_t *mutex, LogStatus *out_status, void *user_data) {
    (void)mutex;
    UnlockHookCtx *ctx = (UnlockHookCtx *)user_data;
    ctx->unlock_calls++;
    *out_status = LOG_STATUS_PLATFORM_FAILURE;
    return LOGCORE_TEST_MUTEX_HOOK_OVERRIDE;
}

static void test_logger_unlock_failure_marks_logger_faulted(void) {
    Logger *logger = NULL;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_create(&logger));

    UnlockHookCtx ctx = {0};
    LogCoreTestPlatformHooks hooks = {0};
    hooks.mutex_unlock = unlock_fail_override;
    hooks.user_data = &ctx;
    TEST_ASSERT_TRUE(logcore_test_set_platform_hooks(&hooks));

    /* set_level takes the mutex and then unlocks; unlock hook forces failure. */
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_PLATFORM_FAILURE, logcore_logger_set_level(logger, LOG_LEVEL_DEBUG));
    logcore_test_reset_platform_hooks();
    TEST_ASSERT_TRUE_MESSAGE(ctx.unlock_calls >= 1, "unlock hook should have been called");

    /* Logger must be FAULTED: operations fail with PLATFORM_FAILURE / not ACTIVE. */
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    const LogStatus log_status = logcore_logger_log(logger, LOG_LEVEL_ERROR, &result, NULL, "after-fault");
    TEST_ASSERT_TRUE_MESSAGE(log_status == LOG_STATUS_PLATFORM_FAILURE || log_status == LOG_STATUS_NOT_APPLICABLE,
                             "log after fault must report failure/not-applicable");
    if (log_status == LOG_STATUS_PLATFORM_FAILURE) {
        TEST_ASSERT_EQUAL_INT((int)LOG_RESULT_PLATFORM_FAILURE, (int)result);
    }

    bool is_active = true;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_logger_is_active(logger, &is_active));
    TEST_ASSERT_FALSE_MESSAGE(is_active, "faulted logger must not be active");

    /* Logger is FAULTED/terminal by contract and cannot be destroyed via API.
     * Free the allocation directly to satisfy leak sanitizers in this test;
     * the underlying mutex was not actually unlocked (hook overrode unlock). */
    logcore_internal_free(logger);
    logger = NULL;
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_concurrent_log_same_logger_no_lost_or_corrupted_records);
    RUN_TEST(test_concurrent_set_level_while_logging);
    RUN_TEST(test_concurrent_file_sink_reserve_same_path);
    RUN_TEST(test_concurrent_add_sinks_same_logger);
    RUN_TEST(test_concurrent_independent_loggers_isolated);
    RUN_TEST(test_concurrent_console_sinks_no_interleaved_records);
    RUN_TEST(test_logger_lifecycle_states_and_operations_after_destroy);
    RUN_TEST(test_concurrent_mixed_operations_on_same_logger);
    RUN_TEST(test_logger_destroy_window_rejects_new_operations);
    RUN_TEST(test_logger_lock_retries_on_mutex_trylock_contention);
    RUN_TEST(test_logger_lock_wait_interrupted_when_destroying);
    RUN_TEST(test_logger_unlock_failure_marks_logger_faulted);
    return UNITY_END();
}
