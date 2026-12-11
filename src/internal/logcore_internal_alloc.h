#ifndef LOGCORE_INTERNAL_ALLOC_H
#define LOGCORE_INTERNAL_ALLOC_H

#include "internal/logcore_test_api.h"
#include "platform/logcore_platform.h"

#include <stddef.h>

LOGCORE_TEST_API void *logcore_internal_alloc(size_t size);
LOGCORE_TEST_API void logcore_internal_free(void *ptr);
LOGCORE_TEST_API int logcore_internal_mutex_init_should_fail(void);
/* -1: no hook, 0: hook failed, 1: hook provided value */
LOGCORE_TEST_API int logcore_internal_platform_utc_now_hook(LogCoreUtcTime *out_time);
/* returns 1 if override (out_status set), 0 if delegate/no hook */
LOGCORE_TEST_API int logcore_internal_mutex_trylock_hook(logcore_platform_mutex_t *mutex, LogStatus *out_status);
LOGCORE_TEST_API int logcore_internal_mutex_unlock_hook(logcore_platform_mutex_t *mutex, LogStatus *out_status);

#endif /* LOGCORE_INTERNAL_ALLOC_H */
