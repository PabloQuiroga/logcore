#ifndef LOGCORE_SINK_INTERNAL_H
#define LOGCORE_SINK_INTERNAL_H

#include "logcore/custom_sink.h"
#include "logcore/logger.h"
#include "platform/logcore_platform.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    LOGCORE_SINK_LIFECYCLE_ACTIVE = 0,
    LOGCORE_SINK_LIFECYCLE_DESTROYING = 1,
    LOGCORE_SINK_LIFECYCLE_DESTROYED = 2
};

struct Sink {
    LogSinkType type;
    uint64_t id;
    logcore_atomic_int_t level;
    logcore_atomic_int_t lifecycle_state;
    bool ownership_transferred;
    bool destroy_callback_called;
    LogSinkWriteFn write;
    LogSinkFlushFn flush;
    LogSinkDestroyFn destroy;
    void *user_data;
};

LogStatus logcore_internal_sink_init_base(Sink *sink, LogSinkType type);
bool logcore_internal_sink_is_active(const Sink *sink);
bool logcore_internal_sink_ownership_transferred(const Sink *sink);
void logcore_internal_sink_mark_ownership_transferred(Sink *sink);
LogStatus logcore_internal_sink_destroy_owned(Sink **sink);

#endif /* LOGCORE_SINK_INTERNAL_H */
