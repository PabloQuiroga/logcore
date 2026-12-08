#ifndef LOGCORE_TIMESTAMP_H
#define LOGCORE_TIMESTAMP_H

#include "logcore/logger.h"
#include "platform/logcore_platform.h"

#include <stddef.h>

/* RF-009: formats UTC time as YYYY-MM-DDTHH:MM:SS.mmmZ (24 chars) into buffer.
 * out buffer must have room for 24 chars; null terminator is written when
 * buffer_size >= 25. Returns BUFFER_TOO_SMALL if insufficient. */
LOGCORE_TEST_API LogStatus logcore_internal_timestamp_format_utc(
    const LogCoreUtcTime *utc,
    char *buffer,
    size_t buffer_size
);

#endif /* LOGCORE_TIMESTAMP_H */
