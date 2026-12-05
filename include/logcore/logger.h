#ifndef LOGCORE_LOGGER_H
#define LOGCORE_LOGGER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "logcore/export.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct Logger Logger;

typedef enum {
    LOG_LEVEL_TRACE = 0,
    LOG_LEVEL_DEBUG = 1,
    LOG_LEVEL_INFO = 2,
    LOG_LEVEL_WARN = 3,
    LOG_LEVEL_ERROR = 4,
    LOG_LEVEL_FATAL = 5
} LogLevel;

typedef enum {
    LOG_STATUS_OK = 0,
    LOG_STATUS_INVALID_ARGUMENT = 1,
    LOG_STATUS_OUT_OF_MEMORY = 2,
    LOG_STATUS_INTERNAL_ERROR = 3,
    LOG_STATUS_PLATFORM_FAILURE = 4,
    LOG_STATUS_BUFFER_TOO_SMALL = 5,
    LOG_STATUS_NOT_APPLICABLE = 6
} LogStatus;

LOGCORE_API LogStatus logcore_logger_create(Logger **out_logger);

LOGCORE_API LogStatus logcore_logger_destroy(Logger **logger);

LOGCORE_API LogStatus logcore_logger_set_level(
    Logger *logger,
    LogLevel level
);

LOGCORE_API LogStatus logcore_logger_get_level(
    const Logger *logger,
    LogLevel *out_level
);

LOGCORE_API LogStatus logcore_logger_get_name(
    const Logger *logger,
    const char **out_name
);

LOGCORE_API LogStatus logcore_logger_get_sink_count(
    const Logger *logger,
    size_t *out_count
);

LOGCORE_API LogStatus logcore_logger_is_active(
    const Logger *logger,
    bool *out_is_active
);

#ifdef __cplusplus
}
#endif

#endif /* LOGCORE_LOGGER_H */
