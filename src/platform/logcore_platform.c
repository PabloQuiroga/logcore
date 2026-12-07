#include "platform/logcore_platform.h"
#include "internal/logcore_internal_alloc.h"

#if !defined(_WIN32)
  #include <errno.h>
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
