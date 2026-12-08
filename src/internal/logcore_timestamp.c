#include "internal/logcore_timestamp.h"

#include <stddef.h>

static void logcore_internal_u32_to_dec(char *dst, unsigned value, int digits) {
    for (int i = digits - 1; i >= 0; i--) {
        dst[i] = (char)('0' + (value % 10U));
        value /= 10U;
    }
}

LOGCORE_TEST_API LogStatus logcore_internal_timestamp_format_utc(
    const LogCoreUtcTime *utc,
    char *buffer,
    size_t buffer_size
) {
    if (utc == NULL || buffer == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (utc->month < 1 || utc->month > 12 ||
        utc->day < 1 || utc->day > 31 ||
        utc->hour < 0 || utc->hour > 23 ||
        utc->minute < 0 || utc->minute > 59 ||
        utc->second < 0 || utc->second > 60 ||
        utc->millisecond < 0 || utc->millisecond > 999) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    /* "YYYY-MM-DDTHH:MM:SS.mmmZ" = 24 chars + NUL */
    if (buffer_size < 25) {
        return LOG_STATUS_BUFFER_TOO_SMALL;
    }

    logcore_internal_u32_to_dec(&buffer[0], (unsigned)utc->year, 4);
    buffer[4] = '-';
    logcore_internal_u32_to_dec(&buffer[5], (unsigned)utc->month, 2);
    buffer[7] = '-';
    logcore_internal_u32_to_dec(&buffer[8], (unsigned)utc->day, 2);
    buffer[10] = 'T';
    logcore_internal_u32_to_dec(&buffer[11], (unsigned)utc->hour, 2);
    buffer[13] = ':';
    logcore_internal_u32_to_dec(&buffer[14], (unsigned)utc->minute, 2);
    buffer[16] = ':';
    logcore_internal_u32_to_dec(&buffer[17], (unsigned)utc->second, 2);
    buffer[19] = '.';
    logcore_internal_u32_to_dec(&buffer[20], (unsigned)utc->millisecond, 3);
    buffer[23] = 'Z';
    buffer[24] = '\0';
    return LOG_STATUS_OK;
}
