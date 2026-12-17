#ifndef LOGCORE_PLATFORM_H
#define LOGCORE_PLATFORM_H

#include "logcore/logger.h"
#include "internal/logcore_test_api.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
    int millisecond;
} LogCoreUtcTime;

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
typedef SRWLOCK logcore_platform_mutex_t;
#define LOGCORE_PLATFORM_MUTEX_INITIALIZER SRWLOCK_INIT
#else
#include <pthread.h>
typedef pthread_mutex_t logcore_platform_mutex_t;
#define LOGCORE_PLATFORM_MUTEX_INITIALIZER PTHREAD_MUTEX_INITIALIZER
#endif

#if defined(_MSC_VER)
typedef struct {
    volatile long value;
} logcore_atomic_int_t;
typedef struct {
    volatile char value;
} logcore_atomic_bool_t;
#elif !defined(__STDC_NO_ATOMICS__)
#include <stdatomic.h>
typedef atomic_int logcore_atomic_int_t;
typedef atomic_bool logcore_atomic_bool_t;
#else
#error "LogCore requires C11 atomics or MSVC Interlocked intrinsics"
#endif

LogStatus logcore_platform_mutex_init(logcore_platform_mutex_t *mutex);
LogStatus logcore_platform_mutex_trylock(logcore_platform_mutex_t *mutex);
LogStatus logcore_platform_mutex_lock(logcore_platform_mutex_t *mutex);
LogStatus logcore_platform_mutex_unlock(logcore_platform_mutex_t *mutex);
LogStatus logcore_platform_mutex_destroy(logcore_platform_mutex_t *mutex);

LOGCORE_TEST_API LogStatus logcore_platform_utc_now(LogCoreUtcTime *out_time);

LOGCORE_TEST_API void logcore_atomic_int_init(logcore_atomic_int_t *obj, int value);
LOGCORE_TEST_API int logcore_atomic_int_load(const logcore_atomic_int_t *obj);
LOGCORE_TEST_API void logcore_atomic_int_store(logcore_atomic_int_t *obj, int value);
LOGCORE_TEST_API int logcore_atomic_int_exchange(logcore_atomic_int_t *obj, int value);
LOGCORE_TEST_API int logcore_atomic_int_fetch_add(logcore_atomic_int_t *obj, int value);

LOGCORE_TEST_API void logcore_atomic_bool_init(logcore_atomic_bool_t *obj, bool value);
LOGCORE_TEST_API bool logcore_atomic_bool_load(const logcore_atomic_bool_t *obj);
LOGCORE_TEST_API void logcore_atomic_bool_store(logcore_atomic_bool_t *obj, bool value);
LOGCORE_TEST_API bool logcore_atomic_bool_compare_exchange(logcore_atomic_bool_t *obj, bool expected, bool desired);

#endif /* LOGCORE_PLATFORM_H */
