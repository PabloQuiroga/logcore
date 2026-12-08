#include "internal/logcore_internal_alloc.h"
#include "internal/logcore_sink_internal.h"
#include "logcore/sink.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    FILE *stream;
} LogCoreConsoleContext;

static logcore_platform_mutex_t *g_console_mutex;
static logcore_atomic_bool_t g_console_mutex_ready;

static LogStatus logcore_internal_console_mutex_acquire(void) {
    if (logcore_atomic_bool_load(&g_console_mutex_ready)) {
        return logcore_platform_mutex_lock(g_console_mutex);
    }
    logcore_platform_mutex_t *mutex = (logcore_platform_mutex_t *)logcore_internal_alloc(sizeof(*mutex));
    if (mutex == NULL) {
        return LOG_STATUS_OUT_OF_MEMORY;
    }
    const LogStatus status = logcore_platform_mutex_init(mutex);
    if (status != LOG_STATUS_OK) {
        logcore_internal_free(mutex);
        return status;
    }
    g_console_mutex = mutex;
    logcore_atomic_bool_store(&g_console_mutex_ready, true);
    return logcore_platform_mutex_lock(g_console_mutex);
}

static LogStatus logcore_internal_console_mutex_release(void) {
    if (!logcore_atomic_bool_load(&g_console_mutex_ready)) {
        return LOG_STATUS_INTERNAL_ERROR;
    }
    return logcore_platform_mutex_unlock(g_console_mutex);
}

static LogLevel logcore_internal_console_record_level(const char *record, size_t record_size) {
    if (record == NULL || record_size < 27U) {
        return LOG_LEVEL_INFO;
    }
    /* Layout: TIMESTAMP(24) ' [' LEVELNAME ']' ... '\n' */
    size_t i = 26;
    const size_t start = i;
    while (i < record_size && record[i] >= 'A' && record[i] <= 'Z') {
        i++;
    }
    const size_t len = i - start;
    static const char *const level_names[6] = {
        "TRACE", "DEBUG", "INFO", "WARN", "ERROR", "FATAL"
    };
    for (int level = 0; level < 6; level++) {
        if (strlen(level_names[level]) == len && strncmp(record + start, level_names[level], len) == 0) {
            return (LogLevel)level;
        }
    }
    return LOG_LEVEL_INFO;
}

static LogStatus logcore_internal_console_write(void *user_data, const char *record, size_t record_size) {
    LogCoreConsoleContext *ctx = (LogCoreConsoleContext *)user_data;
    if (ctx == NULL || record == NULL || record_size == 0U) {
        return LOG_STATUS_INTERNAL_ERROR;
    }
    const LogStatus lock_status = logcore_internal_console_mutex_acquire();
    if (lock_status != LOG_STATUS_OK) {
        return lock_status;
    }
    const LogLevel level = logcore_internal_console_record_level(record, record_size);
    ctx->stream = (level >= LOG_LEVEL_WARN) ? (FILE *)stderr : (FILE *)stdout;
    const LogStatus write_status = (fwrite(record, 1U, record_size, ctx->stream) == record_size) ? LOG_STATUS_OK : LOG_STATUS_INTERNAL_ERROR;
    const LogStatus release_status = logcore_internal_console_mutex_release();
    if (release_status != LOG_STATUS_OK) {
        return release_status;
    }
    return write_status;
}

static LogStatus logcore_internal_console_flush(void *user_data) {
    LogCoreConsoleContext *ctx = (LogCoreConsoleContext *)user_data;
    if (ctx == NULL || ctx->stream == NULL) {
        return LOG_STATUS_INTERNAL_ERROR;
    }
    const LogStatus lock_status = logcore_internal_console_mutex_acquire();
    if (lock_status != LOG_STATUS_OK) {
        return lock_status;
    }
    const int flush_result = fflush(ctx->stream);
    const LogStatus release_status = logcore_internal_console_mutex_release();
    if (release_status != LOG_STATUS_OK) {
        return release_status;
    }
    if (flush_result != 0) {
        return LOG_STATUS_INTERNAL_ERROR;
    }
    return LOG_STATUS_OK;
}

static logcore_atomic_int_t g_next_sink_id;
static logcore_atomic_int_t g_next_sink_id_init;

static void logcore_internal_sink_id_init_once(void) {
    if (logcore_atomic_int_exchange(&g_next_sink_id_init, 1) == 0) {
        logcore_atomic_int_store(&g_next_sink_id, 1);
    }
}

static uint64_t logcore_internal_sink_next_id(void) {
    logcore_internal_sink_id_init_once();
    /* IDs are unique within process lifetime; not reused. */
    return (uint64_t)logcore_atomic_int_fetch_add(&g_next_sink_id, 1);
}

LogStatus logcore_internal_sink_init_base(Sink *sink, LogSinkType type) {
    if (sink == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    sink->type = type;
    sink->id = logcore_internal_sink_next_id();
    if (sink->id == 0) {
        return LOG_STATUS_INTERNAL_ERROR;
    }
    logcore_atomic_int_store(&sink->level, (int)LOG_LEVEL_TRACE);
    logcore_atomic_int_store(&sink->lifecycle_state, LOGCORE_SINK_LIFECYCLE_ACTIVE);
    sink->ownership_transferred = false;
    sink->destroy_callback_called = false;
    sink->write = NULL;
    sink->flush = NULL;
    sink->destroy = NULL;
    sink->user_data = NULL;
    return LOG_STATUS_OK;
}

bool logcore_internal_sink_is_active(const Sink *sink) {
    if (sink == NULL) {
        return false;
    }
    return logcore_atomic_int_load(&sink->lifecycle_state) == LOGCORE_SINK_LIFECYCLE_ACTIVE;
}

bool logcore_internal_sink_ownership_transferred(const Sink *sink) {
    if (sink == NULL) {
        return false;
    }
    return sink->ownership_transferred;
}

void logcore_internal_sink_mark_ownership_transferred(Sink *sink) {
    if (sink == NULL) {
        return;
    }
    sink->ownership_transferred = true;
}

LogStatus logcore_internal_sink_destroy_owned(Sink **sink) {
    if (sink == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (*sink == NULL) {
        return LOG_STATUS_OK;
    }

    Sink *obj = *sink;
    const int state = logcore_atomic_int_load(&obj->lifecycle_state);
    if (state == LOGCORE_SINK_LIFECYCLE_DESTROYED) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    logcore_atomic_int_store(&obj->lifecycle_state, LOGCORE_SINK_LIFECYCLE_DESTROYING);

    if (obj->type == LOG_SINK_TYPE_CUSTOM && obj->destroy != NULL &&
        obj->ownership_transferred && !obj->destroy_callback_called) {
        obj->destroy_callback_called = true;
        obj->destroy(obj->user_data);
    }
    if (obj->type == LOG_SINK_TYPE_CONSOLE && obj->user_data != NULL) {
        logcore_internal_free(obj->user_data);
        obj->user_data = NULL;
    }

    logcore_atomic_int_store(&obj->lifecycle_state, LOGCORE_SINK_LIFECYCLE_DESTROYED);
    logcore_internal_free(obj);
    *sink = NULL;
    return LOG_STATUS_OK;
}

static bool logcore_internal_sink_level_is_valid(LogLevel level) {
    return level >= LOG_LEVEL_TRACE && level <= LOG_LEVEL_FATAL;
}

LogStatus logcore_sink_get_type(const Sink *sink, LogSinkType *out_type) {
    if (sink == NULL || out_type == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    *out_type = sink->type;
    return LOG_STATUS_OK;
}

LogStatus logcore_sink_get_id(const Sink *sink, uint64_t *out_id) {
    if (sink == NULL || out_id == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    *out_id = sink->id;
    return LOG_STATUS_OK;
}

LogStatus logcore_sink_is_active(const Sink *sink, bool *out_is_active) {
    if (sink == NULL || out_is_active == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    const int state = logcore_atomic_int_load(&sink->lifecycle_state);
    *out_is_active = (state == LOGCORE_SINK_LIFECYCLE_ACTIVE);
    return LOG_STATUS_OK;
}

LogStatus logcore_sink_get_level(const Sink *sink, LogLevel *out_level) {
    if (sink == NULL || out_level == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    *out_level = (LogLevel)logcore_atomic_int_load(&sink->level);
    return LOG_STATUS_OK;
}

LogStatus logcore_sink_set_level(Sink *sink, LogLevel level) {
    if (sink == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (!logcore_internal_sink_level_is_valid(level)) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (sink->ownership_transferred) {
        return LOG_STATUS_NOT_APPLICABLE;
    }
    const int state = logcore_atomic_int_load(&sink->lifecycle_state);
    if (state != LOGCORE_SINK_LIFECYCLE_ACTIVE) {
        return LOG_STATUS_NOT_APPLICABLE;
    }
    logcore_atomic_int_store(&sink->level, (int)level);
    return LOG_STATUS_OK;
}

LogStatus logcore_console_sink_create(Sink **out_sink) {
    if (out_sink == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    *out_sink = NULL;

    LogCoreConsoleContext *ctx = (LogCoreConsoleContext *)logcore_internal_alloc(sizeof(*ctx));
    if (ctx == NULL) {
        return LOG_STATUS_OUT_OF_MEMORY;
    }
    ctx->stream = (FILE *)stdout;

    Sink *sink = (Sink *)logcore_internal_alloc(sizeof(*sink));
    if (sink == NULL) {
        logcore_internal_free(ctx);
        return LOG_STATUS_OUT_OF_MEMORY;
    }

    LogStatus status = logcore_internal_sink_init_base(sink, LOG_SINK_TYPE_CONSOLE);
    if (status != LOG_STATUS_OK) {
        logcore_internal_free(ctx);
        logcore_internal_free(sink);
        return status;
    }

    sink->write = logcore_internal_console_write;
    sink->flush = logcore_internal_console_flush;
    sink->user_data = ctx;

    *out_sink = sink;
    return LOG_STATUS_OK;
}

LogStatus logcore_custom_sink_create(
    LogSinkWriteFn write,
    LogSinkFlushFn flush,
    LogSinkDestroyFn destroy,
    void *user_data,
    Sink **out_sink
) {
    if (out_sink != NULL) {
        *out_sink = NULL;
    }
    if (write == NULL || out_sink == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    Sink *sink = (Sink *)logcore_internal_alloc(sizeof(*sink));
    if (sink == NULL) {
        return LOG_STATUS_OUT_OF_MEMORY;
    }

    LogStatus status = logcore_internal_sink_init_base(sink, LOG_SINK_TYPE_CUSTOM);
    if (status != LOG_STATUS_OK) {
        logcore_internal_free(sink);
        return status;
    }

    sink->write = write;
    sink->flush = flush;
    sink->destroy = destroy;
    sink->user_data = user_data;

    *out_sink = sink;
    return LOG_STATUS_OK;
}

LogStatus logcore_custom_sink_destroy(Sink **sink) {
    if (sink == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (*sink == NULL) {
        return LOG_STATUS_OK;
    }

    Sink *obj = *sink;
    if (obj->type != LOG_SINK_TYPE_CUSTOM) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (obj->ownership_transferred) {
        return LOG_STATUS_NOT_APPLICABLE;
    }

    const int state = logcore_atomic_int_load(&obj->lifecycle_state);
    if (state == LOGCORE_SINK_LIFECYCLE_DESTROYED) {
        /* Inconsistent external pointer for a destroyed object; keep pointer unchanged. */
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    logcore_atomic_int_store(&obj->lifecycle_state, LOGCORE_SINK_LIFECYCLE_DESTROYING);

    /* destroy(user_data) is NOT called here: ownership was not transferred to a Logger. */
    logcore_atomic_int_store(&obj->lifecycle_state, LOGCORE_SINK_LIFECYCLE_DESTROYED);
    logcore_internal_free(obj);
    *sink = NULL;
    return LOG_STATUS_OK;
}

LogStatus logcore_console_sink_destroy(Sink **sink) {
    if (sink == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (*sink == NULL) {
        return LOG_STATUS_OK;
    }
    Sink *obj = *sink;
    if (obj->type != LOG_SINK_TYPE_CONSOLE) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (obj->ownership_transferred) {
        return LOG_STATUS_NOT_APPLICABLE;
    }
    const int state = logcore_atomic_int_load(&obj->lifecycle_state);
    if (state == LOGCORE_SINK_LIFECYCLE_DESTROYED) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    logcore_atomic_int_store(&obj->lifecycle_state, LOGCORE_SINK_LIFECYCLE_DESTROYING);
    logcore_atomic_int_store(&obj->lifecycle_state, LOGCORE_SINK_LIFECYCLE_DESTROYED);
    if (obj->user_data != NULL) {
        logcore_internal_free(obj->user_data);
        obj->user_data = NULL;
    }
    logcore_internal_free(obj);
    *sink = NULL;
    return LOG_STATUS_OK;
}

LogStatus logcore_file_sink_destroy(Sink **sink) {
    if (sink == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    if (*sink == NULL) {
        return LOG_STATUS_OK;
    }
    if ((*sink)->type != LOG_SINK_TYPE_FILE) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    return LOG_STATUS_INTERNAL_ERROR;
}

LogStatus logcore_file_sink_create(
    const char *path,
    bool append,
    Sink **out_sink
) {
    if (out_sink == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    *out_sink = NULL;
    if (path == NULL || path[0] == '\0') {
        return LOG_STATUS_INVALID_ARGUMENT;
    }
    (void)append;
    return LOG_STATUS_INTERNAL_ERROR;
}
