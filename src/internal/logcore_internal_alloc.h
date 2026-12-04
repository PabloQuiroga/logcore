#ifndef LOGCORE_INTERNAL_ALLOC_H
#define LOGCORE_INTERNAL_ALLOC_H

#include "internal/logcore_test_api.h"

#include <stddef.h>

LOGCORE_TEST_API void *logcore_internal_alloc(size_t size);
LOGCORE_TEST_API void logcore_internal_free(void *ptr);
LOGCORE_TEST_API int logcore_internal_mutex_init_should_fail(void);

#endif /* LOGCORE_INTERNAL_ALLOC_H */
