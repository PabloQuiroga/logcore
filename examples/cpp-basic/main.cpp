#include <logcore/logcore.h>

#include <cstdio>

namespace {

int fail(const char *step, LogStatus status) {
    std::fprintf(stderr, "%s failed with status=%d\n", step, static_cast<int>(status));
    return 1;
}

} // namespace

int main() {
    Logger *logger = NULL;
    Sink *sink = NULL;
    LogStatus status = LOG_STATUS_OK;

    status = logcore_logger_create(&logger);
    if (status != LOG_STATUS_OK) {
        return fail("logcore_logger_create", status);
    }

    status = logcore_logger_set_name(logger, "example-cpp");
    if (status != LOG_STATUS_OK) {
        (void)logcore_logger_destroy(&logger);
        return fail("logcore_logger_set_name", status);
    }

    status = logcore_console_sink_create(&sink);
    if (status != LOG_STATUS_OK) {
        (void)logcore_logger_destroy(&logger);
        return fail("logcore_console_sink_create", status);
    }

    status = logcore_logger_add_sink(logger, &sink);
    if (status != LOG_STATUS_OK) {
        (void)logcore_console_sink_destroy(&sink);
        (void)logcore_logger_destroy(&logger);
        return fail("logcore_logger_add_sink", status);
    }

    status = LOGCORE_INFO(logger, "hello from %s", "LogCore C++");
    if (status != LOG_STATUS_OK) {
        (void)logcore_logger_destroy(&logger);
        return fail("LOGCORE_INFO", status);
    }

    status = LOGCORE_WARN(logger, "example finished");
    if (status != LOG_STATUS_OK) {
        (void)logcore_logger_destroy(&logger);
        return fail("LOGCORE_WARN", status);
    }

    status = logcore_logger_destroy(&logger);
    if (status != LOG_STATUS_OK) {
        return fail("logcore_logger_destroy", status);
    }

    return 0;
}
