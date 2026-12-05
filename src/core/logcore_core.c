#include "logcore/logcore.h"
#include "internal/logcore_internal.h"
#include "internal/logcore_internal_alloc.h"

#include <stdlib.h>
#include <string.h>

static LogStatus logcore_internal_acquire_gate(Logger *logger) {
    for (;;) {
        if (logcore_atomic_bool_compare_exchange(&logger->admission_gate, false, true)) {
            return LOG_STATUS_OK;
        }

        const int state = logcore_atomic_int_load(&logger->lifecycle_state);
        if (state != LOGCORE_LIFECYCLE_ACTIVE) {
            return LOG_STATUS_NOT_APPLICABLE;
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
            return LOG_STATUS_NOT_APPLICABLE;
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
        return logcore_internal_unlock(logger);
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
    logger->sink_count = 0;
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

    const LogStatus status = logcore_platform_mutex_destroy(&instance->mutex);
    if (status != LOG_STATUS_OK) {
        return status;
    }
    instance->mutex_initialized = false;

    logcore_atomic_int_store(&instance->lifecycle_state, LOGCORE_LIFECYCLE_DESTROYED);
    logcore_internal_free(instance->name);
    logcore_internal_free(instance);
    *logger = NULL;

    return LOG_STATUS_OK;
}

static bool logcore_internal_level_is_valid(LogLevel level) {
    return level >= LOG_LEVEL_TRACE && level <= LOG_LEVEL_FATAL;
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

LogStatus logcore_logger_get_name(const Logger *logger, const char **out_name) {
    if (logger == NULL || out_name == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    LogStatus status = logcore_internal_lock((Logger *)logger);
    if (status != LOG_STATUS_OK) {
        return status;
    }

    *out_name = logger->name;

    return logcore_internal_unlock((Logger *)logger);
}

LogStatus logcore_logger_get_sink_count(const Logger *logger, size_t *out_count) {
    if (logger == NULL || out_count == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    LogStatus status = logcore_internal_lock((Logger *)logger);
    if (status != LOG_STATUS_OK) {
        return status;
    }

    *out_count = logger->sink_count;

    return logcore_internal_unlock((Logger *)logger);
}

LogStatus logcore_logger_is_active(const Logger *logger, bool *out_is_active) {
    if (logger == NULL || out_is_active == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    const int state = logcore_atomic_int_load(&logger->lifecycle_state);
    *out_is_active = (state == LOGCORE_LIFECYCLE_ACTIVE);

    return LOG_STATUS_OK;
}
