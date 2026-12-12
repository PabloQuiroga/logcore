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
typedef struct Sink Sink;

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

typedef enum {
    LOG_RESULT_NOT_EXECUTED = 0,
    LOG_RESULT_OK = 1,
    LOG_RESULT_NO_SINKS = 2,
    LOG_RESULT_INVALID_FORMAT = 3,
    LOG_RESULT_MESSAGE_TOO_LARGE = 4,
    LOG_RESULT_OUT_OF_MEMORY = 5,
    LOG_RESULT_SINK_FAILURE = 6,
    LOG_RESULT_PLATFORM_FAILURE = 7,
    LOG_RESULT_INVALID_STATE = 8,
    LOG_RESULT_FILTERED = 9,
    LOG_RESULT_INTERNAL_ERROR = 10
} LogResult;

typedef enum {
    LOG_SINK_TYPE_CONSOLE = 0,
    LOG_SINK_TYPE_FILE = 1,
    LOG_SINK_TYPE_CUSTOM = 2
} LogSinkType;

typedef enum {
    LOG_SINK_ERROR_WRITE = 0,
    LOG_SINK_ERROR_FLUSH = 1,
    LOG_SINK_ERROR_INVALID_STATE = 2
} LogSinkErrorType;

typedef struct {
    uint64_t sink_id;
    LogSinkErrorType error_type;
    int platform_error_code;
    LogStatus callback_status;
} LogSinkError;

typedef struct {
    LogSinkError *sink_errors;
    size_t sink_errors_capacity;
    size_t sink_errors_count;
    size_t sink_errors_total;
    bool sink_errors_truncated;
} LogDiagnostic;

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

LOGCORE_API LogStatus logcore_logger_set_name(
    Logger *logger,
    const char *name
);

LOGCORE_API LogStatus logcore_logger_get_name(
    const Logger *logger,
    const char **out_name
);

LOGCORE_API LogStatus logcore_logger_copy_name(
    const Logger *logger,
    char *buffer,
    size_t buffer_size,
    size_t *out_required_size
);

LOGCORE_API LogStatus logcore_logger_get_sink_count(
    const Logger *logger,
    size_t *out_count
);

LOGCORE_API LogStatus logcore_logger_get_sink(
    const Logger *logger,
    size_t index,
    const Sink **out_sink
);

LOGCORE_API LogStatus logcore_logger_add_sink(
    Logger *logger,
    Sink **sink
);

LOGCORE_API LogStatus logcore_logger_is_active(
    const Logger *logger,
    bool *out_is_active
);

LOGCORE_API LogStatus logcore_logger_log(
    Logger *logger,
    LogLevel level,
    LogResult *out_result,
    LogDiagnostic *out_diagnostic,
    const char *format,
    ...
);

LOGCORE_API LogStatus logcore_logger_log_simple(
    Logger *logger,
    LogLevel level,
    const char *format,
    ...
);

#ifndef LOGCORE_DISABLE_TRACE
#define LOGCORE_TRACE(logger, ...) logcore_logger_log_simple((logger), LOG_LEVEL_TRACE, __VA_ARGS__)
#else
#define LOGCORE_TRACE(...) ((LogStatus)LOG_STATUS_OK)
#endif

#ifndef LOGCORE_DISABLE_DEBUG
#define LOGCORE_DEBUG(logger, ...) logcore_logger_log_simple((logger), LOG_LEVEL_DEBUG, __VA_ARGS__)
#else
#define LOGCORE_DEBUG(...) ((LogStatus)LOG_STATUS_OK)
#endif

#ifndef LOGCORE_DISABLE_INFO
#define LOGCORE_INFO(logger, ...) logcore_logger_log_simple((logger), LOG_LEVEL_INFO, __VA_ARGS__)
#else
#define LOGCORE_INFO(...) ((LogStatus)LOG_STATUS_OK)
#endif

#ifndef LOGCORE_DISABLE_WARN
#define LOGCORE_WARN(logger, ...) logcore_logger_log_simple((logger), LOG_LEVEL_WARN, __VA_ARGS__)
#else
#define LOGCORE_WARN(...) ((LogStatus)LOG_STATUS_OK)
#endif

#ifndef LOGCORE_DISABLE_ERROR
#define LOGCORE_ERROR(logger, ...) logcore_logger_log_simple((logger), LOG_LEVEL_ERROR, __VA_ARGS__)
#else
#define LOGCORE_ERROR(...) ((LogStatus)LOG_STATUS_OK)
#endif

#ifndef LOGCORE_DISABLE_FATAL
#define LOGCORE_FATAL(logger, ...) logcore_logger_log_simple((logger), LOG_LEVEL_FATAL, __VA_ARGS__)
#else
#define LOGCORE_FATAL(...) ((LogStatus)LOG_STATUS_OK)
#endif

#ifdef __cplusplus
}
#endif

#endif /* LOGCORE_LOGGER_H */
