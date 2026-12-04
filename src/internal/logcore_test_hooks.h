#ifndef LOGCORE_TEST_HOOKS_H
#define LOGCORE_TEST_HOOKS_H

#include <stddef.h>

/*
 * Internal test-only hooks (spec §10.4). Not part of public API, not exported,
 * not installed. Configure before creating any LogCore instances and do not
 * modify while instances are active.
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

typedef struct {
    LogCoreTestMutexInitResult (*mutex_init)(void *user_data);
    void *user_data;
} LogCoreTestPlatformHooks;

int logcore_test_set_allocator(const LogCoreTestAllocator *allocator);
void logcore_test_reset_allocator(void);

int logcore_test_set_platform_hooks(const LogCoreTestPlatformHooks *hooks);
void logcore_test_reset_platform_hooks(void);

void logcore_test_reset_all(void);

#endif /* LOGCORE_TEST_HOOKS_H */
