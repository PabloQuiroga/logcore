#ifndef LOGCORE_CUSTOM_SINK_H
#define LOGCORE_CUSTOM_SINK_H

#ifdef __cplusplus
extern "C" {
#endif

#include "logcore/export.h"
#include "logcore/logger.h"
#include "logcore/sink.h"

#include <stddef.h>

typedef LogStatus (*LogSinkWriteFn)(
    void *user_data,
    const char *record,
    size_t record_size
);

typedef LogStatus (*LogSinkFlushFn)(
    void *user_data
);

typedef void (*LogSinkDestroyFn)(
    void *user_data
);

LOGCORE_API LogStatus logcore_custom_sink_create(
    LogSinkWriteFn write,
    LogSinkFlushFn flush,
    LogSinkDestroyFn destroy,
    void *user_data,
    Sink **out_sink
);

#ifdef __cplusplus
}
#endif

#endif /* LOGCORE_CUSTOM_SINK_H */
