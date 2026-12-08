#include "internal/logcore_record.h"

#include <stddef.h>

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
) {
    (void)timestamp_utc;
    (void)level;
    (void)logger_name;
    (void)logger_name_len;
    (void)message;
    (void)message_len;
    (void)out;
    (void)out_size;
    (void)out_required_size;
    return LOG_STATUS_INVALID_ARGUMENT;
}
