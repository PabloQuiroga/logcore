#ifndef LOGCORE_SINK_H
#define LOGCORE_SINK_H

#ifdef __cplusplus
extern "C" {
#endif

#include "logcore/export.h"
#include "logcore/logger.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct Sink Sink;

LOGCORE_API LogStatus logcore_sink_get_type(
    const Sink *sink,
    LogSinkType *out_type
);

LOGCORE_API LogStatus logcore_sink_get_id(
    const Sink *sink,
    uint64_t *out_id
);

LOGCORE_API LogStatus logcore_sink_is_active(
    const Sink *sink,
    bool *out_is_active
);

LOGCORE_API LogStatus logcore_sink_set_level(
    Sink *sink,
    LogLevel level
);

LOGCORE_API LogStatus logcore_sink_get_level(
    const Sink *sink,
    LogLevel *out_level
);

LOGCORE_API LogStatus logcore_console_sink_create(
    Sink **out_sink
);

LOGCORE_API LogStatus logcore_console_sink_destroy(Sink **sink);
LOGCORE_API LogStatus logcore_file_sink_create(
    const char *path,
    bool append,
    Sink **out_sink
);
LOGCORE_API LogStatus logcore_file_sink_destroy(Sink **sink);
LOGCORE_API LogStatus logcore_custom_sink_destroy(Sink **sink);

#ifdef __cplusplus
}
#endif

#endif /* LOGCORE_SINK_H */
