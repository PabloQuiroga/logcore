#include "platform/logcore_platform.h"
#include "internal/logcore_internal_alloc.h"

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
#else
  #include <errno.h>
  #include <time.h>
#endif

#if defined(_MSC_VER)
  #include <intrin.h>
#endif

LogStatus logcore_platform_mutex_init(logcore_platform_mutex_t *mutex) {
    if (mutex == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    if (logcore_internal_mutex_init_should_fail()) {
        return LOG_STATUS_PLATFORM_FAILURE;
    }

#if defined(_WIN32)
    InitializeSRWLock(mutex);
    return LOG_STATUS_OK;
#else
    if (pthread_mutex_init(mutex, NULL) != 0) {
        return LOG_STATUS_PLATFORM_FAILURE;
    }
    return LOG_STATUS_OK;
#endif
}

LogStatus logcore_platform_mutex_trylock(logcore_platform_mutex_t *mutex) {
    if (mutex == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    {
        LogStatus hook_status = LOG_STATUS_OK;
        if (logcore_internal_mutex_trylock_hook(mutex, &hook_status)) {
            return hook_status;
        }
    }

#if defined(_WIN32)
    if (TryAcquireSRWLockExclusive(mutex)) {
        return LOG_STATUS_OK;
    }
    return LOG_STATUS_NOT_APPLICABLE;
#else
    const int result = pthread_mutex_trylock(mutex);
    if (result == 0) {
        return LOG_STATUS_OK;
    }
    if (result == EBUSY) {
        return LOG_STATUS_NOT_APPLICABLE;
    }
    return LOG_STATUS_PLATFORM_FAILURE;
#endif
}

LogStatus logcore_platform_mutex_lock(logcore_platform_mutex_t *mutex) {
    if (mutex == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

#if defined(_WIN32)
    AcquireSRWLockExclusive(mutex);
    return LOG_STATUS_OK;
#else
    if (pthread_mutex_lock(mutex) != 0) {
        return LOG_STATUS_PLATFORM_FAILURE;
    }
    return LOG_STATUS_OK;
#endif
}

LogStatus logcore_platform_mutex_unlock(logcore_platform_mutex_t *mutex) {
    if (mutex == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    {
        LogStatus hook_status = LOG_STATUS_OK;
        if (logcore_internal_mutex_unlock_hook(mutex, &hook_status)) {
            return hook_status;
        }
    }

#if defined(_WIN32)
    ReleaseSRWLockExclusive(mutex);
    return LOG_STATUS_OK;
#else
    if (pthread_mutex_unlock(mutex) != 0) {
        return LOG_STATUS_PLATFORM_FAILURE;
    }
    return LOG_STATUS_OK;
#endif
}

LogStatus logcore_platform_mutex_destroy(logcore_platform_mutex_t *mutex) {
    if (mutex == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

#if defined(_WIN32)
    (void)mutex;
    return LOG_STATUS_OK;
#else
    if (pthread_mutex_destroy(mutex) != 0) {
        return LOG_STATUS_PLATFORM_FAILURE;
    }
    return LOG_STATUS_OK;
#endif
}

LOGCORE_TEST_API void logcore_atomic_int_init(logcore_atomic_int_t *obj, int value) {
#if defined(_MSC_VER)
    obj->value = (long)value;
#else
    atomic_init(obj, value);
#endif
}

LOGCORE_TEST_API int logcore_atomic_int_load(const logcore_atomic_int_t *obj) {
#if defined(_MSC_VER)
    return (int)_InterlockedCompareExchange((volatile long *)&obj->value, 0, 0);
#else
    return atomic_load_explicit(obj, memory_order_acquire);
#endif
}

LOGCORE_TEST_API void logcore_atomic_int_store(logcore_atomic_int_t *obj, int value) {
#if defined(_MSC_VER)
    _InterlockedExchange(&obj->value, (long)value);
#else
    atomic_store_explicit(obj, value, memory_order_release);
#endif
}

LOGCORE_TEST_API int logcore_atomic_int_exchange(logcore_atomic_int_t *obj, int value) {
#if defined(_MSC_VER)
    return (int)_InterlockedExchange(&obj->value, (long)value);
#else
    return atomic_exchange_explicit(obj, value, memory_order_acq_rel);
#endif
}

LOGCORE_TEST_API int logcore_atomic_int_fetch_add(logcore_atomic_int_t *obj, int value) {
#if defined(_MSC_VER)
    return (int)_InterlockedExchangeAdd(&obj->value, (long)value);
#else
    return atomic_fetch_add_explicit(obj, value, memory_order_acq_rel);
#endif
}

LOGCORE_TEST_API void logcore_atomic_bool_init(logcore_atomic_bool_t *obj, bool value) {
#if defined(_MSC_VER)
    obj->value = value ? 1 : 0;
#else
    atomic_init(obj, value);
#endif
}

LOGCORE_TEST_API bool logcore_atomic_bool_load(const logcore_atomic_bool_t *obj) {
#if defined(_MSC_VER)
    return _InterlockedCompareExchange8((volatile char *)&obj->value, 0, 0) != 0;
#else
    return atomic_load_explicit(obj, memory_order_acquire);
#endif
}

LOGCORE_TEST_API void logcore_atomic_bool_store(logcore_atomic_bool_t *obj, bool value) {
#if defined(_MSC_VER)
    _InterlockedExchange8(&obj->value, value ? 1 : 0);
#else
    atomic_store_explicit(obj, value, memory_order_release);
#endif
}

LOGCORE_TEST_API bool logcore_atomic_bool_compare_exchange(logcore_atomic_bool_t *obj, bool expected, bool desired) {
#if defined(_MSC_VER)
    const char expected_raw = expected ? 1 : 0;
    const char desired_raw = desired ? 1 : 0;
    const char observed = _InterlockedCompareExchange8(&obj->value, desired_raw, expected_raw);
    return observed == expected_raw;
#else
    return atomic_compare_exchange_strong_explicit(
        obj,
        &expected,
        desired,
        memory_order_acq_rel,
        memory_order_acquire
    );
#endif
}

static void logcore_internal_utc_from_epoch_ms(int64_t epoch_ms, LogCoreUtcTime *out_time) {
    /* Civil-from-days algorithm (Howard Hinnant, public domain). */
    int64_t days = epoch_ms / 86400000LL;
    int ms = (int)(epoch_ms % 86400000LL);
    if (ms < 0) {
        ms += 86400000;
        days -= 1;
    }
    out_time->millisecond = ms % 1000;
    const int sod = ms / 1000;
    out_time->second = sod % 60;
    out_time->minute = (sod / 60) % 60;
    out_time->hour = sod / 3600;

    days += 719468; /* shift to civil epoch */
    const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    const unsigned doe = (unsigned)(days - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int y = (int)yoe + (int)era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    const unsigned d = doy - (153 * mp + 2) / 5 + 1;
    const unsigned m = mp + (mp < 10 ? 3 : -9);
    y += (m <= 2);
    out_time->year = y;
    out_time->month = (int)m;
    out_time->day = (int)d;
}

LOGCORE_TEST_API LogStatus logcore_platform_utc_now(LogCoreUtcTime *out_time) {
    if (out_time == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    const int hook = logcore_internal_platform_utc_now_hook(out_time);
    if (hook == 0) {
        return LOG_STATUS_PLATFORM_FAILURE;
    }
    if (hook > 0) {
        return LOG_STATUS_OK;
    }

#if defined(_WIN32)
    FILETIME ft;
    GetSystemTimePreciseAsFileTime(&ft);
    ULARGE_INTEGER uli;
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    /* 100-ns intervals since 1601-01-01 -> Unix epoch ms */
    const uint64_t intervals = uli.QuadPart;
    const uint64_t unix_intervals = 116444736000000000ULL;
    if (intervals < unix_intervals) {
        return LOG_STATUS_PLATFORM_FAILURE;
    }
    const int64_t epoch_ms = (int64_t)((intervals - unix_intervals) / 10000ULL);
    logcore_internal_utc_from_epoch_ms(epoch_ms, out_time);
    return LOG_STATUS_OK;
#else
    struct timespec ts;
    if (timespec_get(&ts, TIME_UTC) != TIME_UTC) {
        return LOG_STATUS_PLATFORM_FAILURE;
    }
    int64_t epoch_ms = (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000L);
    logcore_internal_utc_from_epoch_ms(epoch_ms, out_time);
    return LOG_STATUS_OK;
#endif
}
