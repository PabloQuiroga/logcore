#include "internal/logcore_test_hooks.h"

#include <stdlib.h>

static void *logcore_default_alloc(size_t size, void *user_data) {
    (void)user_data;
    return malloc(size);
}

static void logcore_default_dealloc(void *ptr, void *user_data) {
    (void)user_data;
    free(ptr);
}

static LogCoreTestAllocator g_allocator = {
    logcore_default_alloc,
    logcore_default_dealloc,
    NULL
};

static LogCoreTestPlatformHooks g_platform_hooks = { NULL, NULL, NULL, NULL, NULL };

LOGCORE_TEST_API int logcore_test_set_allocator(const LogCoreTestAllocator *allocator) {
    if (allocator == NULL || allocator->alloc == NULL || allocator->dealloc == NULL) {
        return 0;
    }
    g_allocator = *allocator;
    return 1;
}

LOGCORE_TEST_API void logcore_test_reset_allocator(void) {
    g_allocator.alloc = logcore_default_alloc;
    g_allocator.dealloc = logcore_default_dealloc;
    g_allocator.user_data = NULL;
}

LOGCORE_TEST_API int logcore_test_set_platform_hooks(const LogCoreTestPlatformHooks *hooks) {
    if (hooks == NULL) {
        return 0;
    }
    g_platform_hooks = *hooks;
    return 1;
}

LOGCORE_TEST_API void logcore_test_reset_platform_hooks(void) {
    g_platform_hooks.mutex_init = NULL;
    g_platform_hooks.user_data = NULL;
    g_platform_hooks.utc_now = NULL;
    g_platform_hooks.mutex_trylock = NULL;
    g_platform_hooks.mutex_unlock = NULL;
}

LOGCORE_TEST_API void logcore_test_reset_all(void) {
    logcore_test_reset_allocator();
    logcore_test_reset_platform_hooks();
}

LOGCORE_TEST_API void *logcore_internal_alloc(size_t size) {
    return g_allocator.alloc(size, g_allocator.user_data);
}

LOGCORE_TEST_API void logcore_internal_free(void *ptr) {
    g_allocator.dealloc(ptr, g_allocator.user_data);
}

LOGCORE_TEST_API int logcore_internal_mutex_init_should_fail(void) {
    if (g_platform_hooks.mutex_init == NULL) {
        return 0;
    }
    return g_platform_hooks.mutex_init(g_platform_hooks.user_data) == LOGCORE_TEST_MUTEX_INIT_FAIL;
}

LOGCORE_TEST_API int logcore_internal_platform_utc_now_hook(LogCoreUtcTime *out_time) {
    if (g_platform_hooks.utc_now == NULL) {
        return -1;
    }
    return (g_platform_hooks.utc_now(out_time, g_platform_hooks.user_data) == LOGCORE_TEST_TIME_OK) ? 1 : 0;
}

LOGCORE_TEST_API int logcore_internal_mutex_trylock_hook(logcore_platform_mutex_t *mutex, LogStatus *out_status) {
    if (g_platform_hooks.mutex_trylock == NULL || out_status == NULL) {
        return 0;
    }
    if (g_platform_hooks.mutex_trylock(mutex, out_status, g_platform_hooks.user_data) == LOGCORE_TEST_MUTEX_HOOK_OVERRIDE) {
        return 1;
    }
    return 0;
}

LOGCORE_TEST_API int logcore_internal_mutex_unlock_hook(logcore_platform_mutex_t *mutex, LogStatus *out_status) {
    if (g_platform_hooks.mutex_unlock == NULL || out_status == NULL) {
        return 0;
    }
    if (g_platform_hooks.mutex_unlock(mutex, out_status, g_platform_hooks.user_data) == LOGCORE_TEST_MUTEX_HOOK_OVERRIDE) {
        return 1;
    }
    return 0;
}
