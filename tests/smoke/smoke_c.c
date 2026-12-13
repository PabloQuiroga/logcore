#include "logcore/logcore.h"

#include <stddef.h>

int main(void) {
    Logger *logger = NULL;
    Sink *sink = NULL;
    LogResult result = LOG_RESULT_NOT_EXECUTED;
    LogDiagnostic diagnostic = {0};

    if (logcore_logger_create(&logger) != LOG_STATUS_OK)
        return 1;
    if (logcore_console_sink_create(&sink) != LOG_STATUS_OK)
        return 2;
    if (logcore_logger_add_sink(logger, &sink) != LOG_STATUS_OK)
        return 3;
    if (logcore_logger_log(logger, LOG_LEVEL_INFO, &result, &diagnostic, "smoke %s", "c") != LOG_STATUS_OK)
        return 4;
    if (result != LOG_RESULT_OK)
        return 5;
    if (logcore_logger_destroy(&logger) != LOG_STATUS_OK)
        return 6;
    return 0;
}
