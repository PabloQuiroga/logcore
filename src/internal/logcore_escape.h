#ifndef LOGCORE_ESCAPE_H
#define LOGCORE_ESCAPE_H

#include "logcore/logger.h"
#include "internal/logcore_test_api.h"

#include <stddef.h>

/*
 * Internal escape utility (RF-010). Not part of the installed public API.
 * Exported only for tests when LOGCORE_BUILD_TESTS=ON.
 * Escapes bytes for log record construction; input is a byte sequence with
 * explicit length (may contain NUL).
 */
LOGCORE_TEST_API LogStatus logcore_internal_escape(
    const char *input,
    size_t input_len,
    char *output,
    size_t output_size,
    size_t *out_required_size
);

#endif /* LOGCORE_ESCAPE_H */
