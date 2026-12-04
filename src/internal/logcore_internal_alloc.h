#ifndef LOGCORE_INTERNAL_ALLOC_H
#define LOGCORE_INTERNAL_ALLOC_H

#include <stddef.h>

void *logcore_internal_alloc(size_t size);
void logcore_internal_free(void *ptr);
int logcore_internal_mutex_init_should_fail(void);

#endif /* LOGCORE_INTERNAL_ALLOC_H */
