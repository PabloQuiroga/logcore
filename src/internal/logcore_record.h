#ifndef LOGCORE_RECORD_H
#define LOGCORE_RECORD_H

#include "logcore/logger.h"
#include "internal/logcore_test_api.h"

#include <stddef.h>

/*
 * Formats a complete log record per RF-009:
 *   TIMESTAMP [LEVEL] [LOGGER_NAME] MESSAGE\n
 * Logger name field is omitted entirely when logger_name is NULL.
 * Name and message are escaped per RF-010 using explicit lengths.
 *
 * timestamp_utc must point to a 24-char formatted UTC timestamp
 * (YYYY-MM-DDTHH:MM:SS.mmmZ), not NUL-terminated requirement is relaxed by
 * taking it as a pointer; it is treated as 24 bytes.
 *
 * Returns LOG_STATUS_OK on success.
 * Returns LOG_STATUS_INVALID_ARGUMENT for invalid arguments.
 * Returns LOG_STATUS_BUFFER_TOO_SMALL when output buffer is insufficient;
 * in that case out_required_size (if not NULL) receives required size including
 * final NUL, and no partial output is written.
 */
LOGCORE_TEST_API LogStatus logcore_internal_record_format(
    const char *timestamp_utc,
    LogLevel level,
    const char *logger_name,
    size_t logger_name_len,
    const char *message,
    size_t message_len,
    char *out,
    size_t out_size,
    size_t *out_required_size
);

#endif /* LOGCORE_RECORD_H */
