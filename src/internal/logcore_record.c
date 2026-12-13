#include "internal/logcore_record.h"

#include "internal/logcore_escape.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static const char *logcore_internal_level_name(LogLevel level) {
    switch (level) {
        case LOG_LEVEL_TRACE:
            return "TRACE";
        case LOG_LEVEL_DEBUG:
            return "DEBUG";
        case LOG_LEVEL_INFO:
            return "INFO";
        case LOG_LEVEL_WARN:
            return "WARN";
        case LOG_LEVEL_ERROR:
            return "ERROR";
        case LOG_LEVEL_FATAL:
            return "FATAL";
        default:
            return NULL;
    }
}

static void logcore_internal_put_mem(char *out, size_t *pos, const void *src, size_t len) {
    memcpy(out + *pos, src, len);
    *pos += len;
}

static void logcore_internal_put_char(char *out, size_t *pos, char c) {
    out[*pos] = c;
    (*pos)++;
}

static LogStatus logcore_internal_escape_measure(
    const char *input,
    size_t input_len,
    size_t *out_required) {
    LogStatus st = logcore_internal_escape(input, input_len, NULL, 0, out_required);
    if (st == LOG_STATUS_BUFFER_TOO_SMALL) {
        return LOG_STATUS_OK;
    }
    return st;
}

LOGCORE_TEST_API LogStatus logcore_internal_record_format(
    const char *timestamp_utc,
    LogLevel level,
    const char *logger_name,
    size_t logger_name_len,
    const char *message,
    size_t message_len,
    char *out,
    size_t out_size,
    size_t *out_required_size) {
    const char *level_name = NULL;
    size_t escaped_name_len = 0;
    size_t escaped_msg_len = 0;
    size_t total = 0;
    size_t level_len = 0;
    size_t pos = 0;
    LogStatus st;

    if (timestamp_utc == NULL || message == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (out == NULL && out_size != 0) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (logger_name == NULL && logger_name_len != 0) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    level_name = logcore_internal_level_name(level);
    if (level_name == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    /* timestamp is expected as 24 chars: YYYY-MM-DDTHH:MM:SS.mmmZ */
    if (strlen(timestamp_utc) != 24U) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    st = logcore_internal_escape_measure(message, message_len, &escaped_msg_len);
    if (st != LOG_STATUS_OK) {
        return st;
    }
    if (logger_name != NULL) {
        st = logcore_internal_escape_measure(logger_name, logger_name_len, &escaped_name_len);
        if (st != LOG_STATUS_OK) {
            return st;
        }
    }

    level_len = strlen(level_name);
    /* "TIMESTAMP [LEVEL] " + optional "[NAME] " + "MESSAGE\n" + NUL */
    total = 24U + 2U + level_len + 2U;
    if (logger_name != NULL) {
        if (escaped_name_len > (SIZE_MAX - total - 3U)) {
            return LOG_STATUS_INTERNAL_ERROR;
        }
        total += 1U + escaped_name_len + 2U; /* [name] + space */
    }
    if (escaped_msg_len > (SIZE_MAX - total - 2U)) {
        return LOG_STATUS_INTERNAL_ERROR;
    }
    total += escaped_msg_len + 1U + 1U; /* message + \n + NUL */

    if (out_required_size != NULL) {
        *out_required_size = total;
    }
    if (out == NULL || out_size < total) {
        return LOG_STATUS_BUFFER_TOO_SMALL;
    }

    logcore_internal_put_mem(out, &pos, timestamp_utc, 24U);
    logcore_internal_put_mem(out, &pos, " [", 2U);
    logcore_internal_put_mem(out, &pos, level_name, level_len);
    logcore_internal_put_mem(out, &pos, "] ", 2U);
    if (logger_name != NULL) {
        size_t used = 0;
        logcore_internal_put_char(out, &pos, '[');
        st = logcore_internal_escape(logger_name, logger_name_len, out + pos, out_size - pos, &used);
        if (st != LOG_STATUS_OK) {
            return st;
        }
        pos += used;
        logcore_internal_put_mem(out, &pos, "] ", 2U);
    }

    {
        size_t used = 0;
        st = logcore_internal_escape(message, message_len, out + pos, out_size - pos, &used);
        if (st != LOG_STATUS_OK) {
            return st;
        }
        pos += used;
    }

    logcore_internal_put_char(out, &pos, '\n');
    out[pos] = '\0';
    return LOG_STATUS_OK;
}
