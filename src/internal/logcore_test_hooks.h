#ifndef LOGCORE_TEST_HOOKS_H
#define LOGCORE_TEST_HOOKS_H

#include "internal/logcore_test_api.h"
#include "platform/logcore_platform.h"

#include <stddef.h>

/*
 * Internal test-only hooks (spec §10.4). Not part of public API, not installed.
 * Exported only in test builds so tests can configure the same hook state used
 * by LogCore in shared builds. Configure before creating any LogCore instances
 * and do not modify while instances are active.
 */

typedef struct {
    void *(*alloc)(size_t size, void *user_data);
    void (*dealloc)(void *ptr, void *user_data);
    void *user_data;
} LogCoreTestAllocator;

typedef enum {
    LOGCORE_TEST_MUTEX_INIT_OK = 0,
    LOGCORE_TEST_MUTEX_INIT_FAIL = 1
} LogCoreTestMutexInitResult;

typedef enum {
    LOGCORE_TEST_TIME_OK = 0,
    LOGCORE_TEST_TIME_FAIL = 1
} LogCoreTestTimeResult;

typedef enum {
    LOGCORE_TEST_MUTEX_HOOK_DELEGATE = 0,
    LOGCORE_TEST_MUTEX_HOOK_OVERRIDE = 1
} LogCoreTestMutexHookResult;

typedef struct {
    LogCoreTestMutexInitResult (*mutex_init)(void *user_data);
    void *user_data;
    LogCoreTestTimeResult (*utc_now)(LogCoreUtcTime *out_time, void *user_data);
    LogCoreTestMutexHookResult (*mutex_trylock)(logcore_platform_mutex_t *mutex, LogStatus *out_status, void *user_data);
    LogCoreTestMutexHookResult (*mutex_unlock)(logcore_platform_mutex_t *mutex, LogStatus *out_status, void *user_data);
} LogCoreTestPlatformHooks;

LOGCORE_TEST_API int logcore_test_set_allocator(const LogCoreTestAllocator *allocator);
LOGCORE_TEST_API void logcore_test_reset_allocator(void);

LOGCORE_TEST_API int logcore_test_set_platform_hooks(const LogCoreTestPlatformHooks *hooks);
LOGCORE_TEST_API void logcore_test_reset_platform_hooks(void);

LOGCORE_TEST_API void logcore_test_reset_all(void);

#endif /* LOGCORE_TEST_HOOKS_H */
