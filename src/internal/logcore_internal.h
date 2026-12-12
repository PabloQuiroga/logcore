#ifndef LOGCORE_INTERNAL_H
#define LOGCORE_INTERNAL_H

#include "logcore/logger.h"
#include "logcore/sink.h"
#include "platform/logcore_platform.h"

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
    Sink **sinks;
    size_t sink_count;
    size_t sink_capacity;
    logcore_atomic_int_t lifecycle_state;
    logcore_atomic_bool_t admission_gate;
    logcore_platform_mutex_t mutex;
    bool mutex_initialized;
};

LogStatus logcore_internal_lock(Logger *logger);
LogStatus logcore_internal_unlock(Logger *logger);

#endif /* LOGCORE_INTERNAL_H */
