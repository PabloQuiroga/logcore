#include "logcore/logcore.h"
#include "internal/logcore_internal.h"
#include "internal/logcore_internal_alloc.h"
#include "internal/logcore_record.h"
#include "internal/logcore_sink_internal.h"
#include "internal/logcore_timestamp.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static LogStatus logcore_internal_state_error(int state) {
    if (state == LOGCORE_LIFECYCLE_FAULTED) {
        return LOG_STATUS_PLATFORM_FAILURE;
    }
    if (state == LOGCORE_LIFECYCLE_DESTROYING || state == LOGCORE_LIFECYCLE_DESTROYED) {
        return LOG_STATUS_NOT_APPLICABLE;
    }
    return LOG_STATUS_INTERNAL_ERROR;
}

static LogStatus logcore_internal_acquire_gate(Logger *logger) {
    for (;;) {
        if (logcore_atomic_bool_compare_exchange(&logger->admission_gate, false, true)) {
            return LOG_STATUS_OK;
        }

        const int state = logcore_atomic_int_load(&logger->lifecycle_state);
        if (state != LOGCORE_LIFECYCLE_ACTIVE) {
            return logcore_internal_state_error(state);
        }
    }
}

static void logcore_internal_release_gate(Logger *logger) {
    logcore_atomic_bool_store(&logger->admission_gate, false);
}

LogStatus logcore_internal_lock(Logger *logger) {
    if (logger == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    for (;;) {
        LogStatus status = logcore_internal_acquire_gate(logger);
        if (status != LOG_STATUS_OK) {
            return status;
        }

        const int state = logcore_atomic_int_load(&logger->lifecycle_state);
        if (state != LOGCORE_LIFECYCLE_ACTIVE) {
            logcore_internal_release_gate(logger);
            return logcore_internal_state_error(state);
        }

        status = logcore_platform_mutex_trylock(&logger->mutex);
        logcore_internal_release_gate(logger);

        if (status == LOG_STATUS_OK) {
            break;
        }
        if (status != LOG_STATUS_NOT_APPLICABLE) {
            return status;
        }
    }

    const int state = logcore_atomic_int_load(&logger->lifecycle_state);
    if (state != LOGCORE_LIFECYCLE_ACTIVE) {
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return logcore_internal_state_error(state);
    }

    return LOG_STATUS_OK;
}

LogStatus logcore_internal_unlock(Logger *logger) {
    if (logger == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    const LogStatus gate_status = logcore_internal_acquire_gate(logger);
    if (gate_status != LOG_STATUS_OK) {
        logcore_atomic_int_store(&logger->lifecycle_state, LOGCORE_LIFECYCLE_FAULTED);
        return LOG_STATUS_PLATFORM_FAILURE;
    }

    const LogStatus status = logcore_platform_mutex_unlock(&logger->mutex);
    if (status != LOG_STATUS_OK) {
        logcore_atomic_int_store(&logger->lifecycle_state, LOGCORE_LIFECYCLE_FAULTED);
    }
    logcore_internal_release_gate(logger);

    return status;
}

LogStatus logcore_logger_create(Logger **out_logger) {
    if (out_logger == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    *out_logger = NULL;

    Logger *logger = (Logger *)logcore_internal_alloc(sizeof(*logger));
    if (logger == NULL) {
        return LOG_STATUS_OUT_OF_MEMORY;
    }

    memset(logger, 0, sizeof(*logger));
    logger->level = LOG_LEVEL_INFO;
    logger->name = NULL;
    logger->sinks = NULL;
    logger->sink_count = 0;
    logger->sink_capacity = 0;
    logger->mutex_initialized = false;
    logcore_atomic_int_init(&logger->lifecycle_state, LOGCORE_LIFECYCLE_ACTIVE);
    logcore_atomic_bool_init(&logger->admission_gate, false);

    const LogStatus status = logcore_platform_mutex_init(&logger->mutex);
    if (status != LOG_STATUS_OK) {
        logcore_internal_free(logger);
        return status;
    }
    logger->mutex_initialized = true;

    *out_logger = logger;
    return LOG_STATUS_OK;
}

LogStatus logcore_logger_destroy(Logger **logger) {
    if (logger == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (*logger == NULL) {
        return LOG_STATUS_OK;
    }

    Logger *instance = *logger;
    const int state = logcore_atomic_int_load(&instance->lifecycle_state);
    if (state == LOGCORE_LIFECYCLE_FAULTED) {
        return LOG_STATUS_PLATFORM_FAILURE;
    }
    if (state == LOGCORE_LIFECYCLE_ACTIVE) {
        logcore_atomic_int_store(&instance->lifecycle_state, LOGCORE_LIFECYCLE_DESTROYING);
    } else if (state != LOGCORE_LIFECYCLE_DESTROYING) {
        return LOG_STATUS_INTERNAL_ERROR;
    }

    if (!instance->mutex_initialized) {
        return LOG_STATUS_INTERNAL_ERROR;
    }

    LogStatus destroy_status = LOG_STATUS_OK;

    /* Destroy sinks in reverse insertion order (LIFO). */
    while (instance->sink_count > 0) {
        instance->sink_count--;
        Sink *sink = instance->sinks[instance->sink_count];
        instance->sinks[instance->sink_count] = NULL;
        LogStatus sink_destroy_status = logcore_internal_sink_destroy_owned(&sink);
        if (sink_destroy_status == LOG_STATUS_INTERNAL_ERROR) {
            instance->sinks[instance->sink_count] = sink;
            instance->sink_count++;
            /* Keep DESTROYING: retry via logcore_logger_destroy() is allowed (spec §5.3.1). */
            return LOG_STATUS_INTERNAL_ERROR;
        }
        if (sink_destroy_status == LOG_STATUS_PLATFORM_FAILURE) {
            destroy_status = LOG_STATUS_PLATFORM_FAILURE;
        }
    }

    const LogStatus status = logcore_platform_mutex_destroy(&instance->mutex);
    if (status != LOG_STATUS_OK) {
        return status;
    }
    instance->mutex_initialized = false;

    logcore_atomic_int_store(&instance->lifecycle_state, LOGCORE_LIFECYCLE_DESTROYED);
    logcore_internal_free(instance->sinks);
    instance->sinks = NULL;
    instance->sink_capacity = 0;
    logcore_internal_free(instance->name);
    logcore_internal_free(instance);
    *logger = NULL;

    return destroy_status;
}

static bool logcore_internal_level_is_valid(LogLevel level) {
    return level >= LOG_LEVEL_TRACE && level <= LOG_LEVEL_FATAL;
}

static bool logcore_internal_diagnostic_is_coherent(const LogDiagnostic *diagnostic) {
    if (diagnostic == NULL) {
        return true;
    }
    if (diagnostic->sink_errors_capacity == 0) {
        return diagnostic->sink_errors == NULL;
    }
    return diagnostic->sink_errors != NULL;
}

static void logcore_internal_diagnostic_init(LogDiagnostic *diagnostic) {
    if (diagnostic == NULL) {
        return;
    }
    diagnostic->sink_errors_count = 0;
    diagnostic->sink_errors_total = 0;
    diagnostic->sink_errors_truncated = false;
}

static void logcore_internal_diagnostic_record_sink_error(
    LogDiagnostic *diagnostic,
    uint64_t sink_id,
    LogSinkErrorType error_type,
    LogStatus callback_status) {
    if (diagnostic == NULL) {
        return;
    }
    if (diagnostic->sink_errors_count < diagnostic->sink_errors_capacity &&
        diagnostic->sink_errors != NULL) {
        LogSinkError *entry = &diagnostic->sink_errors[diagnostic->sink_errors_count];
        entry->sink_id = sink_id;
        entry->error_type = error_type;
        entry->platform_error_code = 0;
        entry->callback_status = callback_status;
        diagnostic->sink_errors_count++;
    } else {
        diagnostic->sink_errors_truncated = true;
    }
    diagnostic->sink_errors_total++;
}

static bool logcore_internal_is_digit(char c) {
    return c >= '0' && c <= '9';
}

static bool logcore_internal_is_flag(char c) {
    return c == '-' || c == '+' || c == ' ' || c == '#' || c == '0';
}

static bool logcore_internal_is_length_start(char c) {
    return c == 'h' || c == 'l' || c == 'j' || c == 'z' || c == 't' || c == 'L';
}

static bool logcore_internal_is_conversion(char c) {
    switch (c) {
        case 'd':
        case 'i':
        case 'o':
        case 'u':
        case 'x':
        case 'X':
        case 'f':
        case 'F':
        case 'e':
        case 'E':
        case 'g':
        case 'G':
        case 'a':
        case 'A':
        case 'c':
        case 's':
        case 'p':
        case '%':
            return true;
        default:
            return false;
    }
}

/*
 * Minimal ISO C17 printf syntax validation for RF-003/RF-011.
 * Rejects %n, positional args ($), malformed/incomplete specs.
 * Does not evaluate variadic args and does not allocate memory.
 */
static bool logcore_internal_format_is_valid(const char *format) {
    if (format == NULL) {
        return false;
    }
    for (const char *p = format; *p != '\0'; p++) {
        if (*p != '%') {
            continue;
        }
        p++;
        if (*p == '\0') {
            return false;
        }
        if (*p == '%') {
            continue;
        }

        while (logcore_internal_is_flag(*p)) {
            p++;
        }

        if (*p == '*') {
            p++;
        } else {
            while (logcore_internal_is_digit(*p)) {
                p++;
            }
        }

        if (*p == '.') {
            p++;
            if (*p == '*') {
                p++;
            } else {
                while (logcore_internal_is_digit(*p)) {
                    p++;
                }
            }
        }

        if (logcore_internal_is_length_start(*p)) {
            const char l = *p;
            p++;
            if ((l == 'h' && *p == 'h') || (l == 'l' && *p == 'l')) {
                p++;
            }
        }

        if (*p == '$') {
            return false;
        }
        if (*p == 'n') {
            return false;
        }
        if (!logcore_internal_is_conversion(*p)) {
            return false;
        }
        /* loop increment moves past conversion */
    }
    return true;
}

static LogStatus logcore_internal_log_v(
    Logger *logger,
    LogLevel level,
    LogResult *out_result,
    LogDiagnostic *out_diagnostic,
    const char *format,
    va_list args) {
    if (out_result == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    *out_result = LOG_RESULT_NOT_EXECUTED;

    if (!logcore_internal_diagnostic_is_coherent(out_diagnostic)) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    logcore_internal_diagnostic_init(out_diagnostic);

    if (logger == NULL || format == NULL || !logcore_internal_level_is_valid(level)) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    LogStatus status = logcore_internal_lock(logger);
    if (status != LOG_STATUS_OK) {
        if (status == LOG_STATUS_NOT_APPLICABLE) {
            const int state = logcore_atomic_int_load(&logger->lifecycle_state);
            if (state == LOGCORE_LIFECYCLE_FAULTED) {
                *out_result = LOG_RESULT_PLATFORM_FAILURE;
                return LOG_STATUS_PLATFORM_FAILURE;
            }
            *out_result = LOG_RESULT_INVALID_STATE;
            return LOG_STATUS_OK;
        }
        *out_result = LOG_RESULT_PLATFORM_FAILURE;
        return LOG_STATUS_PLATFORM_FAILURE;
    }

    if (!logcore_internal_format_is_valid(format)) {
        *out_result = LOG_RESULT_INVALID_FORMAT;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_OK;
    }

    if (logger->sink_count == 0) {
        *out_result = LOG_RESULT_NO_SINKS;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_OK;
    }

    if (level < logger->level) {
        *out_result = LOG_RESULT_FILTERED;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_OK;
    }

    /* Select applicable sinks by sink level (FIFO). */
    size_t applicable_count = 0;
    for (size_t i = 0; i < logger->sink_count; i++) {
        Sink *sink = logger->sinks[i];
        if (sink == NULL) {
            continue;
        }
        const LogLevel sink_level = (LogLevel)logcore_atomic_int_load(&sink->level);
        if (level >= sink_level) {
            applicable_count++;
        }
    }
    if (applicable_count == 0) {
        *out_result = LOG_RESULT_FILTERED;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_OK;
    }

    /* Format message with vsnprintf. */
    va_list args_copy;
    va_copy(args_copy, args);
    int formatted_len = vsnprintf(NULL, 0, format, args_copy);
    va_end(args_copy);
    if (formatted_len < 0) {
        *out_result = LOG_RESULT_INTERNAL_ERROR;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_INTERNAL_ERROR;
    }

    /* formatted_len is non-negative int; check representability for size_t + NUL. */
    const size_t message_len = (size_t)formatted_len;
    if ((size_t)formatted_len != message_len) {
        *out_result = LOG_RESULT_MESSAGE_TOO_LARGE;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_OK;
    }
    if (message_len > (SIZE_MAX - 1U)) {
        *out_result = LOG_RESULT_MESSAGE_TOO_LARGE;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_OK;
    }

    char *message_buf = (char *)logcore_internal_alloc(message_len + 1U);
    if (message_buf == NULL) {
        *out_result = LOG_RESULT_OUT_OF_MEMORY;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_OUT_OF_MEMORY;
    }

    va_list args_copy2;
    va_copy(args_copy2, args);
    const int written = vsnprintf(message_buf, message_len + 1U, format, args_copy2);
    va_end(args_copy2);
    if (written < 0 || (size_t)written != message_len) {
        logcore_internal_free(message_buf);
        *out_result = LOG_RESULT_INTERNAL_ERROR;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_INTERNAL_ERROR;
    }

    /* Obtain timestamp once (only when there is at least one applicable sink). */
    LogCoreUtcTime utc_time;
    memset(&utc_time, 0, sizeof(utc_time));
    LogStatus ts_status = logcore_platform_utc_now(&utc_time);
    if (ts_status != LOG_STATUS_OK) {
        logcore_internal_free(message_buf);
        *out_result = LOG_RESULT_PLATFORM_FAILURE;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_PLATFORM_FAILURE;
    }

    char timestamp_buf[25];
    ts_status = logcore_internal_timestamp_format_utc(&utc_time, timestamp_buf, sizeof(timestamp_buf));
    if (ts_status != LOG_STATUS_OK) {
        logcore_internal_free(message_buf);
        *out_result = (ts_status == LOG_STATUS_OUT_OF_MEMORY) ? LOG_RESULT_OUT_OF_MEMORY : LOG_RESULT_PLATFORM_FAILURE;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return (ts_status == LOG_STATUS_OUT_OF_MEMORY) ? LOG_STATUS_OUT_OF_MEMORY : LOG_STATUS_PLATFORM_FAILURE;
    }

    /* Build final record. */
    const char *logger_name = logger->name;
    const size_t logger_name_len = (logger_name != NULL) ? strlen(logger_name) : 0U;
    size_t record_required = 0;
    LogStatus rec_status = logcore_internal_record_format(
        timestamp_buf,
        level,
        logger_name,
        logger_name_len,
        message_buf,
        message_len,
        NULL,
        0,
        &record_required);
    if (rec_status != LOG_STATUS_OK && rec_status != LOG_STATUS_BUFFER_TOO_SMALL) {
        logcore_internal_free(message_buf);
        *out_result = (rec_status == LOG_STATUS_OUT_OF_MEMORY) ? LOG_RESULT_OUT_OF_MEMORY : LOG_RESULT_INTERNAL_ERROR;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return (rec_status == LOG_STATUS_OUT_OF_MEMORY) ? LOG_STATUS_OUT_OF_MEMORY : LOG_STATUS_INTERNAL_ERROR;
    }
    if (record_required == 0 || record_required > (SIZE_MAX)) {
        logcore_internal_free(message_buf);
        *out_result = LOG_RESULT_MESSAGE_TOO_LARGE;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_OK;
    }

    char *record_buf = (char *)logcore_internal_alloc(record_required);
    if (record_buf == NULL) {
        logcore_internal_free(message_buf);
        *out_result = LOG_RESULT_OUT_OF_MEMORY;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_OUT_OF_MEMORY;
    }

    rec_status = logcore_internal_record_format(
        timestamp_buf,
        level,
        logger_name,
        logger_name_len,
        message_buf,
        message_len,
        record_buf,
        record_required,
        &record_required);
    logcore_internal_free(message_buf);
    if (rec_status != LOG_STATUS_OK) {
        logcore_internal_free(record_buf);
        *out_result = (rec_status == LOG_STATUS_OUT_OF_MEMORY) ? LOG_RESULT_OUT_OF_MEMORY : LOG_RESULT_INTERNAL_ERROR;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return (rec_status == LOG_STATUS_OUT_OF_MEMORY) ? LOG_STATUS_OUT_OF_MEMORY : LOG_STATUS_INTERNAL_ERROR;
    }

    /* Distribute to applicable sinks (FIFO). */
    bool sink_failure = false;
    bool internal_error = false;
    for (size_t i = 0; i < logger->sink_count; i++) {
        Sink *sink = logger->sinks[i];
        if (sink == NULL) {
            continue;
        }
        const LogLevel sink_level = (LogLevel)logcore_atomic_int_load(&sink->level);
        if (level < sink_level) {
            continue;
        }

        if (!logcore_internal_sink_is_active(sink)) {
            logcore_internal_diagnostic_record_sink_error(
                out_diagnostic, sink->id, LOG_SINK_ERROR_INVALID_STATE, LOG_STATUS_NOT_APPLICABLE);
            internal_error = true;
            break;
        }

        if (sink->write == NULL) {
            logcore_internal_diagnostic_record_sink_error(
                out_diagnostic, sink->id, LOG_SINK_ERROR_INVALID_STATE, LOG_STATUS_NOT_APPLICABLE);
            internal_error = true;
            break;
        }

        LogStatus write_status = sink->write(sink->user_data, record_buf, record_required - 1U);
        if (write_status != LOG_STATUS_OK) {
            logcore_internal_diagnostic_record_sink_error(
                out_diagnostic, sink->id, LOG_SINK_ERROR_WRITE, write_status);
            sink_failure = true;
            continue;
        }

        if (sink->flush != NULL) {
            const LogStatus flush_status = sink->flush(sink->user_data);
            if (flush_status != LOG_STATUS_OK) {
                logcore_internal_diagnostic_record_sink_error(
                    out_diagnostic, sink->id, LOG_SINK_ERROR_FLUSH, flush_status);
                sink_failure = true;
                continue;
            }
        }
    }

    logcore_internal_free(record_buf);

    if (internal_error) {
        *out_result = LOG_RESULT_INTERNAL_ERROR;
        LogStatus unlock_status = logcore_internal_unlock(logger);
        if (unlock_status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_INTERNAL_ERROR;
    }

    if (sink_failure) {
        *out_result = LOG_RESULT_SINK_FAILURE;
        status = logcore_internal_unlock(logger);
        if (status != LOG_STATUS_OK) {
            *out_result = LOG_RESULT_PLATFORM_FAILURE;
            return LOG_STATUS_PLATFORM_FAILURE;
        }
        return LOG_STATUS_OK;
    }

    *out_result = LOG_RESULT_OK;
    status = logcore_internal_unlock(logger);
    if (status != LOG_STATUS_OK) {
        *out_result = LOG_RESULT_PLATFORM_FAILURE;
        return LOG_STATUS_PLATFORM_FAILURE;
    }
    return LOG_STATUS_OK;
}

LogStatus logcore_logger_set_level(Logger *logger, LogLevel level) {
    if (logger == NULL || !logcore_internal_level_is_valid(level)) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    LogStatus status = logcore_internal_lock(logger);
    if (status != LOG_STATUS_OK) {
        return status;
    }

    logger->level = level;

    return logcore_internal_unlock(logger);
}

LogStatus logcore_logger_get_level(const Logger *logger, LogLevel *out_level) {
    if (logger == NULL || out_level == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    LogStatus status = logcore_internal_lock((Logger *)logger);
    if (status != LOG_STATUS_OK) {
        return status;
    }

    *out_level = logger->level;

    return logcore_internal_unlock((Logger *)logger);
}

static char *logcore_internal_strdup(const char *value) {
    if (value == NULL) {
        return NULL;
    }
    const size_t len = strlen(value);
    char *copy = (char *)logcore_internal_alloc(len + 1U);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, value, len + 1U);
    return copy;
}

LogStatus logcore_logger_set_name(Logger *logger, const char *name) {
    if (logger == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (name != NULL && name[0] == '\0') {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    char *new_name = NULL;
    if (name != NULL) {
        new_name = logcore_internal_strdup(name);
        if (new_name == NULL) {
            return LOG_STATUS_OUT_OF_MEMORY;
        }
    }

    LogStatus status = logcore_internal_lock(logger);
    if (status != LOG_STATUS_OK) {
        logcore_internal_free(new_name);
        return status;
    }

    char *old_name = logger->name;
    logger->name = new_name;

    status = logcore_internal_unlock(logger);
    if (status != LOG_STATUS_OK) {
        /* Best-effort rollback to keep logger consistent; avoid leaking either name. */
        logger->name = old_name;
        logcore_internal_free(new_name);
        return status;
    }

    logcore_internal_free(old_name);
    return LOG_STATUS_OK;
}

LogStatus logcore_logger_get_name(const Logger *logger, const char **out_name) {
    if (logger == NULL || out_name == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    LogStatus status = logcore_internal_lock((Logger *)logger);
    if (status != LOG_STATUS_OK) {
        return status;
    }

    const char *name = logger->name;
    status = logcore_internal_unlock((Logger *)logger);
    if (status != LOG_STATUS_OK) {
        return status;
    }

    *out_name = name;
    return LOG_STATUS_OK;
}

LogStatus logcore_logger_copy_name(
    const Logger *logger,
    char *buffer,
    size_t buffer_size,
    size_t *out_required_size) {
    if (logger == NULL || out_required_size == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (buffer == NULL && buffer_size != 0) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    LogStatus status = logcore_internal_lock((Logger *)logger);
    if (status != LOG_STATUS_OK) {
        return status;
    }

    const char *name = logger->name;
    const size_t required = (name == NULL) ? 0U : (strlen(name) + 1U);

    if (name == NULL) {
        status = logcore_internal_unlock((Logger *)logger);
        if (status != LOG_STATUS_OK) {
            return status;
        }
        *out_required_size = 0;
        return LOG_STATUS_OK;
    }

    if (buffer == NULL || buffer_size < required) {
        status = logcore_internal_unlock((Logger *)logger);
        if (status != LOG_STATUS_OK) {
            return status;
        }
        *out_required_size = required;
        return LOG_STATUS_BUFFER_TOO_SMALL;
    }

    memcpy(buffer, name, required);
    status = logcore_internal_unlock((Logger *)logger);
    if (status != LOG_STATUS_OK) {
        return status;
    }

    *out_required_size = required;
    return LOG_STATUS_OK;
}

LogStatus logcore_logger_get_sink_count(const Logger *logger, size_t *out_count) {
    if (logger == NULL || out_count == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    LogStatus status = logcore_internal_lock((Logger *)logger);
    if (status != LOG_STATUS_OK) {
        return status;
    }

    const size_t count = logger->sink_count;
    status = logcore_internal_unlock((Logger *)logger);
    if (status != LOG_STATUS_OK) {
        return status;
    }

    *out_count = count;
    return LOG_STATUS_OK;
}

LogStatus logcore_logger_get_sink(
    const Logger *logger,
    size_t index,
    const Sink **out_sink) {
    if (logger == NULL || out_sink == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    LogStatus status = logcore_internal_lock((Logger *)logger);
    if (status != LOG_STATUS_OK) {
        return status;
    }

    if (index >= logger->sink_count) {
        LogStatus unlock_status = logcore_internal_unlock((Logger *)logger);
        if (unlock_status != LOG_STATUS_OK) {
            return unlock_status;
        }
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    Sink *sink = logger->sinks[index];
    status = logcore_internal_unlock((Logger *)logger);
    if (status != LOG_STATUS_OK) {
        return status;
    }

    *out_sink = sink;
    return LOG_STATUS_OK;
}

LogStatus logcore_logger_add_sink(Logger *logger, Sink **sink) {
    if (logger == NULL || sink == NULL || *sink == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    Sink *obj = *sink;
    if (obj->ownership_transferred) {
        return LOG_STATUS_NOT_APPLICABLE;
    }
    if (!logcore_internal_sink_is_active(obj)) {
        return LOG_STATUS_NOT_APPLICABLE;
    }

    LogStatus status = logcore_internal_lock(logger);
    if (status != LOG_STATUS_OK) {
        return status;
    }

    if (logger->sink_count == logger->sink_capacity) {
        size_t new_capacity = (logger->sink_capacity == 0) ? 4U : (logger->sink_capacity * 2U);
        if (new_capacity < logger->sink_capacity || new_capacity > (SIZE_MAX / sizeof(*logger->sinks))) {
            LogStatus unlock_status = logcore_internal_unlock(logger);
            if (unlock_status != LOG_STATUS_OK) {
                return unlock_status;
            }
            return LOG_STATUS_OUT_OF_MEMORY;
        }
        Sink **new_sinks = (Sink **)logcore_internal_alloc(new_capacity * sizeof(*new_sinks));
        if (new_sinks == NULL) {
            LogStatus unlock_status = logcore_internal_unlock(logger);
            if (unlock_status != LOG_STATUS_OK) {
                return unlock_status;
            }
            return LOG_STATUS_OUT_OF_MEMORY;
        }
        if (logger->sink_count > 0) {
            memcpy(new_sinks, logger->sinks, logger->sink_count * sizeof(*new_sinks));
        }
        logcore_internal_free(logger->sinks);
        logger->sinks = new_sinks;
        logger->sink_capacity = new_capacity;
    }

    logger->sinks[logger->sink_count] = obj;
    logger->sink_count++;
    logcore_internal_sink_mark_ownership_transferred(obj);

    status = logcore_internal_unlock(logger);
    if (status != LOG_STATUS_OK) {
        /* Ownership transfer completed before unlock failure (per §5.3.3). */
        *sink = NULL;
        return status;
    }

    *sink = NULL;
    return LOG_STATUS_OK;
}

LogStatus logcore_logger_is_active(const Logger *logger, bool *out_is_active) {
    if (logger == NULL || out_is_active == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    const int state = logcore_atomic_int_load(&logger->lifecycle_state);
    *out_is_active = (state == LOGCORE_LIFECYCLE_ACTIVE);

    return LOG_STATUS_OK;
}

LogStatus logcore_logger_log(
    Logger *logger,
    LogLevel level,
    LogResult *out_result,
    LogDiagnostic *out_diagnostic,
    const char *format,
    ...) {
    va_list args;
    va_start(args, format);
    const LogStatus status = logcore_internal_log_v(logger, level, out_result, out_diagnostic, format, args);
    va_end(args);
    return status;
}

LogStatus logcore_logger_log_simple(
    Logger *logger,
    LogLevel level,
    const char *format,
    ...) {
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    va_list args;
    va_start(args, format);
    const LogStatus status = logcore_internal_log_v(logger, level, &result, NULL, format, args);
    va_end(args);
    return status;
}
