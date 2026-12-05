#include "platform/logcore_platform.h"
#include "internal/logcore_internal_alloc.h"

#if !defined(_WIN32)
  #include <errno.h>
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
