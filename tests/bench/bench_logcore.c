#include "logcore/logcore.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <pthread.h>
#include <time.h>
#endif

/* RNF-019 — simple reproducible microbenchmarks (no CI gate). */

static uint64_t now_ns(void) {
#if defined(_WIN32)
    static LARGE_INTEGER freq;
    LARGE_INTEGER counter;
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
    }
    QueryPerformanceCounter(&counter);
    return (uint64_t)((counter.QuadPart * 1000000000ULL) / (uint64_t)freq.QuadPart);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

static LogStatus noop_write(void *user_data, const char *record, size_t record_size) {
    (void)user_data;
    (void)record;
    (void)record_size;
    return LOG_STATUS_OK;
}

static void print_result(const char *name, uint64_t ns, size_t ops) {
    double sec = (double)ns / 1000000000.0;
    double ops_sec = sec > 0.0 ? (double)ops / sec : 0.0;
    double ns_op = ops > 0 ? (double)ns / (double)ops : 0.0;
    printf("%-32s  ops=%zu  total_ms=%.2f  ns/op=%.1f  ops/sec=%.0f\n",
           name, ops, sec * 1000.0, ns_op, ops_sec);
}

static int bench_single(size_t sink_count, size_t messages, int filtered) {
    Logger *logger = NULL;
    if (logcore_logger_create(&logger) != LOG_STATUS_OK)
        return 1;
    if (logcore_logger_set_level(logger, filtered ? LOG_LEVEL_ERROR : LOG_LEVEL_TRACE) != LOG_STATUS_OK)
        return 2;

    for (size_t i = 0; i < sink_count; i++) {
        Sink *sink = NULL;
        if (logcore_custom_sink_create(noop_write, NULL, NULL, NULL, &sink) != LOG_STATUS_OK)
            return 3;
        if (logcore_logger_add_sink(logger, &sink) != LOG_STATUS_OK)
            return 4;
    }

    LogResult result = LOG_RESULT_NOT_EXECUTED;
    LogDiagnostic diag = {0};
    /* warmup */
    for (size_t i = 0; i < 1000; i++) {
        (void)logcore_logger_log(logger, LOG_LEVEL_INFO, &result, &diag, "warmup %zu", i);
    }

    uint64_t start = now_ns();
    for (size_t i = 0; i < messages; i++) {
        (void)logcore_logger_log(logger, LOG_LEVEL_INFO, &result, &diag, "bench msg %zu", i);
    }
    uint64_t end = now_ns();

    char name[64];
    if (filtered) {
        snprintf(name, sizeof(name), "filtered_1sink");
    } else {
        snprintf(name, sizeof(name), "active_%zusinks", sink_count);
    }
    print_result(name, end - start, messages);

    return logcore_logger_destroy(&logger) == LOG_STATUS_OK ? 0 : 5;
}

typedef struct {
    Logger *logger;
    size_t messages;
} BenchWorker;

#if defined(_WIN32)
static DWORD WINAPI bench_worker(void *arg) {
    BenchWorker *w = (BenchWorker *)arg;
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    LogDiagnostic diag = {0};
    for (size_t i = 0; i < w->messages; i++) {
        (void)logcore_logger_log(w->logger, LOG_LEVEL_INFO, &result, &diag, "bench %zu", i);
    }
    return 0;
}
#else
static void *bench_worker(void *arg) {
    BenchWorker *w = (BenchWorker *)arg;
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    LogDiagnostic diag = {0};
    for (size_t i = 0; i < w->messages; i++) {
        (void)logcore_logger_log(w->logger, LOG_LEVEL_INFO, &result, &diag, "bench %zu", i);
    }
    return NULL;
}
#endif

static int bench_threads(size_t thread_count, size_t messages_per_thread) {
    Logger *logger = NULL;
    if (logcore_logger_create(&logger) != LOG_STATUS_OK)
        return 1;
    if (logcore_logger_set_level(logger, LOG_LEVEL_TRACE) != LOG_STATUS_OK)
        return 2;
    Sink *sink = NULL;
    if (logcore_custom_sink_create(noop_write, NULL, NULL, NULL, &sink) != LOG_STATUS_OK)
        return 3;
    if (logcore_logger_add_sink(logger, &sink) != LOG_STATUS_OK)
        return 4;

    BenchWorker workers[16];
    if (thread_count > 16)
        thread_count = 16;
    for (size_t i = 0; i < thread_count; i++) {
        workers[i].logger = logger;
        workers[i].messages = messages_per_thread;
    }

    uint64_t start = now_ns();
#if defined(_WIN32)
    HANDLE threads[16];
    for (size_t i = 0; i < thread_count; i++) {
        threads[i] = CreateThread(NULL, 0, bench_worker, &workers[i], 0, NULL);
        if (threads[i] == NULL)
            return 5;
    }
    WaitForMultipleObjects((DWORD)thread_count, threads, TRUE, INFINITE);
    for (size_t i = 0; i < thread_count; i++)
        CloseHandle(threads[i]);
#else
    pthread_t threads[16];
    for (size_t i = 0; i < thread_count; i++) {
        if (pthread_create(&threads[i], NULL, bench_worker, &workers[i]) != 0)
            return 5;
    }
    for (size_t i = 0; i < thread_count; i++) {
        (void)pthread_join(threads[i], NULL);
    }
#endif
    uint64_t end = now_ns();

    char name[64];
    snprintf(name, sizeof(name), "contention_%zuthreads", thread_count);
    print_result(name, end - start, thread_count * messages_per_thread);

    return logcore_logger_destroy(&logger) == LOG_STATUS_OK ? 0 : 6;
}

int main(void) {
    const size_t messages = 100000;
    printf("LogCore benchmarks (RNF-019)\n");
    printf("messages(single-thread)=%zu\n\n", messages);

    if (bench_single(1, messages, 0) != 0)
        return 1;
    if (bench_single(2, messages, 0) != 0)
        return 2;
    if (bench_single(4, messages, 0) != 0)
        return 3;
    if (bench_single(1, messages, 1) != 0)
        return 4;
    if (bench_threads(2, messages / 2) != 0)
        return 5;
    if (bench_threads(4, messages / 4) != 0)
        return 6;

    printf("\nDone.\n");
    return 0;
}
