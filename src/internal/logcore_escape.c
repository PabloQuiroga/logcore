#include "internal/logcore_escape.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static bool logcore_internal_is_hex_digit(unsigned char c) {
    return (c >= '0' && c <= '9') ||
           (c >= 'A' && c <= 'F') ||
           (c >= 'a' && c <= 'f');
}

static bool logcore_internal_needs_hex_escape(unsigned char c) {
    if (c == 0x00) {
        return true;
    }
    if (c >= 0x01 && c <= 0x08) {
        return true;
    }
    if (c == 0x0B || c == 0x0C) {
        return true;
    }
    if (c >= 0x0E && c <= 0x1F) {
        return true;
    }
    if (c == 0x7F) {
        return true;
    }
    return false;
}

static size_t logcore_internal_escape_char_len(unsigned char c, bool next_is_hex_digit) {
    (void)next_is_hex_digit;
    if (c == '\\') {
        return 2;
    }
    if (c == '\n' || c == '\r' || c == '\t') {
        return 2;
    }
    if (logcore_internal_needs_hex_escape(c)) {
        return next_is_hex_digit ? 5 : 4; /* \xNN or \xNN; */
    }
    return 1;
}

static size_t logcore_internal_write_char(char *output, size_t pos, unsigned char c, bool next_is_hex_digit) {
    static const char hex[] = "0123456789ABCDEF";
    if (c == '\\') {
        output[pos++] = '\\';
        output[pos++] = '\\';
        return pos;
    }
    if (c == '\n') {
        output[pos++] = '\\';
        output[pos++] = 'n';
        return pos;
    }
    if (c == '\r') {
        output[pos++] = '\\';
        output[pos++] = 'r';
        return pos;
    }
    if (c == '\t') {
        output[pos++] = '\\';
        output[pos++] = 't';
        return pos;
    }
    if (logcore_internal_needs_hex_escape(c)) {
        output[pos++] = '\\';
        output[pos++] = 'x';
        output[pos++] = hex[(c >> 4) & 0x0F];
        output[pos++] = hex[c & 0x0F];
        if (next_is_hex_digit) {
            output[pos++] = ';';
        }
        return pos;
    }
    output[pos++] = (char)c;
    return pos;
}

LogStatus logcore_internal_escape(
    const char *input,
    size_t input_len,
    char *output,
    size_t output_size,
    size_t *out_required_size
) {
    if (out_required_size == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (input == NULL && input_len != 0) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (output == NULL && output_size != 0) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    size_t required = 0;
    for (size_t i = 0; i < input_len; i++) {
        const unsigned char c = (unsigned char)input[i];
        bool next_is_hex = false;
        if (logcore_internal_needs_hex_escape(c) && (i + 1) < input_len) {
            next_is_hex = logcore_internal_is_hex_digit((unsigned char)input[i + 1]);
        }
        required += logcore_internal_escape_char_len(c, next_is_hex);
    }

    if (output_size < required) {
        *out_required_size = required;
        return LOG_STATUS_BUFFER_TOO_SMALL;
    }
    if (output == NULL && required != 0) {
        *out_required_size = required;
        return LOG_STATUS_BUFFER_TOO_SMALL;
    }

    size_t pos = 0;
    for (size_t i = 0; i < input_len; i++) {
        const unsigned char c = (unsigned char)input[i];
        bool next_is_hex = false;
        if (logcore_internal_needs_hex_escape(c) && (i + 1) < input_len) {
            next_is_hex = logcore_internal_is_hex_digit((unsigned char)input[i + 1]);
        }
        pos = logcore_internal_write_char(output, pos, c, next_is_hex);
    }

    *out_required_size = required;
    return LOG_STATUS_OK;
}
