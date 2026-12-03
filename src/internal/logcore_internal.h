#ifndef LOGCORE_INTERNAL_H
#define LOGCORE_INTERNAL_H

#include "logcore/logger.h"
#include "platform/logcore_platform.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>

typedef enum {
    LOGCORE_LIFECYCLE_ACTIVE = 0,
    LOGCORE_LIFECYCLE_DESTROYING = 1,
    LOGCORE_LIFECYCLE_DESTROYED = 2,
    LOGCORE_LIFECYCLE_FAULTED = 3
} LogCoreLifecycle;

struct Logger {
    LogLevel level;
    char *name;
    size_t sink_count;
    atomic_int lifecycle_state;
    atomic_bool admission_gate;
    logcore_platform_mutex_t mutex;
    bool mutex_initialized;
};

LogStatus logcore_internal_lock(Logger *logger);
LogStatus logcore_internal_unlock(Logger *logger);

#endif /* LOGCORE_INTERNAL_H */
