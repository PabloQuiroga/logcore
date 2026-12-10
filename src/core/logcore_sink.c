#include "internal/logcore_internal_alloc.h"
#include "internal/logcore_sink_internal.h"
#include "logcore/sink.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <direct.h>
#else
  #include <unistd.h>
#endif

typedef struct {
    FILE *stream;
} LogCoreConsoleContext;

static logcore_platform_mutex_t *g_console_mutex;
static logcore_atomic_bool_t g_console_mutex_ready;

static logcore_atomic_bool_t g_console_mutex_initializing;

static LogStatus logcore_internal_console_mutex_acquire(void) {
    if (logcore_atomic_bool_load(&g_console_mutex_ready)) {
        return logcore_platform_mutex_lock(g_console_mutex);
    }
    if (logcore_atomic_bool_compare_exchange(&g_console_mutex_initializing, false, true)) {
        logcore_platform_mutex_t *mutex = (logcore_platform_mutex_t *)logcore_internal_alloc(sizeof(*mutex));
        if (mutex == NULL) {
            logcore_atomic_bool_store(&g_console_mutex_initializing, false);
            return LOG_STATUS_OUT_OF_MEMORY;
        }
        const LogStatus status = logcore_platform_mutex_init(mutex);
        if (status != LOG_STATUS_OK) {
            logcore_internal_free(mutex);
            logcore_atomic_bool_store(&g_console_mutex_initializing, false);
            return status;
        }
        g_console_mutex = mutex;
        logcore_atomic_bool_store(&g_console_mutex_ready, true);
        logcore_atomic_bool_store(&g_console_mutex_initializing, false);
        return logcore_platform_mutex_lock(g_console_mutex);
    }
    while (!logcore_atomic_bool_load(&g_console_mutex_ready)) {
        /* spin until initializer publishes mutex or clears initializing on failure */
        if (!logcore_atomic_bool_load(&g_console_mutex_initializing) && !logcore_atomic_bool_load(&g_console_mutex_ready)) {
            /* initializer failed; retry as initializer */
            return logcore_internal_console_mutex_acquire();
        }
    }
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

typedef struct {
    FILE *file;
    char *normalized_path;
    logcore_platform_mutex_t mutex;
} LogCoreFileContext;

typedef struct {
    const char *start;
    size_t len;
} LogCorePathSegment;

static logcore_platform_mutex_t *g_reserved_paths_mutex;
static logcore_atomic_bool_t g_reserved_paths_mutex_ready;
static char **g_reserved_paths;
static size_t g_reserved_paths_count;
static size_t g_reserved_paths_capacity;

static logcore_atomic_bool_t g_reserved_paths_mutex_initializing;

static LogStatus logcore_internal_reserved_paths_mutex_lock(void) {
    if (logcore_atomic_bool_load(&g_reserved_paths_mutex_ready)) {
        return logcore_platform_mutex_lock(g_reserved_paths_mutex);
    }
    if (logcore_atomic_bool_compare_exchange(&g_reserved_paths_mutex_initializing, false, true)) {
        logcore_platform_mutex_t *mutex = (logcore_platform_mutex_t *)logcore_internal_alloc(sizeof(*mutex));
        if (mutex == NULL) {
            logcore_atomic_bool_store(&g_reserved_paths_mutex_initializing, false);
            return LOG_STATUS_OUT_OF_MEMORY;
        }
        const LogStatus status = logcore_platform_mutex_init(mutex);
        if (status != LOG_STATUS_OK) {
            logcore_internal_free(mutex);
            logcore_atomic_bool_store(&g_reserved_paths_mutex_initializing, false);
            return status;
        }
        g_reserved_paths_mutex = mutex;
        logcore_atomic_bool_store(&g_reserved_paths_mutex_ready, true);
        logcore_atomic_bool_store(&g_reserved_paths_mutex_initializing, false);
        return logcore_platform_mutex_lock(g_reserved_paths_mutex);
    }
    while (!logcore_atomic_bool_load(&g_reserved_paths_mutex_ready)) {
        if (!logcore_atomic_bool_load(&g_reserved_paths_mutex_initializing) && !logcore_atomic_bool_load(&g_reserved_paths_mutex_ready)) {
            return logcore_internal_reserved_paths_mutex_lock();
        }
    }
    return logcore_platform_mutex_lock(g_reserved_paths_mutex);
}

static LogStatus logcore_internal_reserved_paths_mutex_unlock(void) {
    if (!logcore_atomic_bool_load(&g_reserved_paths_mutex_ready)) {
        return LOG_STATUS_INTERNAL_ERROR;
    }
    return logcore_platform_mutex_unlock(g_reserved_paths_mutex);
}

static bool logcore_internal_normalized_path_reserved(const char *normalized) {
    for (size_t i = 0; i < g_reserved_paths_count; i++) {
        if (strcmp(g_reserved_paths[i], normalized) == 0) {
            return true;
        }
    }
    return false;
}

static LogStatus logcore_internal_reserved_paths_reserve(const char *normalized, bool *out_conflict) {
    *out_conflict = false;
    LogStatus lock_status = logcore_internal_reserved_paths_mutex_lock();
    if (lock_status != LOG_STATUS_OK) {
        return lock_status;
    }
    bool found = false;
    for (size_t i = 0; i < g_reserved_paths_count; i++) {
        if (strcmp(g_reserved_paths[i], normalized) == 0) {
            found = true;
            break;
        }
    }
    LogStatus status = LOG_STATUS_OK;
    if (!found) {
        if (g_reserved_paths_count == g_reserved_paths_capacity) {
            const size_t new_capacity = (g_reserved_paths_capacity == 0U) ? 4U : (g_reserved_paths_capacity * 2U);
            char **new_list = (char **)logcore_internal_alloc(new_capacity * sizeof(*new_list));
            if (new_list == NULL) {
                status = LOG_STATUS_OUT_OF_MEMORY;
            } else {
                if (g_reserved_paths_count > 0U) {
                    memcpy(new_list, g_reserved_paths, g_reserved_paths_count * sizeof(*new_list));
                }
                logcore_internal_free(g_reserved_paths);
                g_reserved_paths = new_list;
                g_reserved_paths_capacity = new_capacity;
            }
        }
        if (status == LOG_STATUS_OK) {
            const size_t len = strlen(normalized) + 1U;
            char *copy = (char *)logcore_internal_alloc(len);
            if (copy == NULL) {
                status = LOG_STATUS_OUT_OF_MEMORY;
            } else {
                memcpy(copy, normalized, len);
                g_reserved_paths[g_reserved_paths_count++] = copy;
            }
        }
    }
    const LogStatus unlock_status = logcore_internal_reserved_paths_mutex_unlock();
    if (unlock_status != LOG_STATUS_OK) {
        return unlock_status;
    }
    *out_conflict = found;
    return status;
}

static void logcore_internal_reserved_paths_release(const char *normalized) {
    LogStatus lock_status = logcore_internal_reserved_paths_mutex_lock();
    if (lock_status != LOG_STATUS_OK) {
        return;
    }
    for (size_t i = 0; i < g_reserved_paths_count; i++) {
        if (strcmp(g_reserved_paths[i], normalized) == 0) {
            logcore_internal_free(g_reserved_paths[i]);
            g_reserved_paths[i] = g_reserved_paths[g_reserved_paths_count - 1U];
            g_reserved_paths_count--;
            break;
        }
    }
    const LogStatus unlock_status = logcore_internal_reserved_paths_mutex_unlock();
    (void)unlock_status;
}

static bool logcore_internal_path_is_sep(char c) {
    return c == '/' || c == '\\';
}

static bool logcore_internal_path_is_absolute(const char *path) {
    if (path == NULL || path[0] == '\0') {
        return false;
    }
    if (logcore_internal_path_is_sep(path[0])) {
        return true;
    }
    if (((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) &&
        path[1] == ':' && (path[2] == '\0' || logcore_internal_path_is_sep(path[2]))) {
        return true;
    }
    return false;
}

static char *logcore_internal_normalize_path(const char *path) {
    char cwd[4096];
#if defined(_WIN32)
    if (_getcwd(cwd, (int)sizeof(cwd)) == NULL) {
        return NULL;
    }
#else
    if (getcwd(cwd, (int)sizeof(cwd)) == NULL) {
        return NULL;
    }
#endif

    char *full = NULL;
    if (logcore_internal_path_is_absolute(path)) {
        const size_t len = strlen(path) + 1U;
        full = (char *)logcore_internal_alloc(len);
        if (full != NULL) {
            memcpy(full, path, len);
        }
    } else {
        const size_t len = strlen(cwd) + strlen(path) + 2U;
        full = (char *)logcore_internal_alloc(len);
        if (full != NULL) {
            sprintf(full, "%s/%s", cwd, path);
        }
    }
    if (full == NULL) {
        return NULL;
    }

    const char *cursor = full;
    char prefix[4] = {0, 0, 0, 0};
    size_t prefix_len = 0U;
    bool has_root = false;
    if (((cursor[0] >= 'A' && cursor[0] <= 'Z') || (cursor[0] >= 'a' && cursor[0] <= 'z')) &&
        cursor[1] == ':') {
        prefix[0] = cursor[0];
        prefix[1] = ':';
        prefix_len = 2U;
        cursor += 2;
        if (logcore_internal_path_is_sep(*cursor)) {
            has_root = true;
            while (logcore_internal_path_is_sep(*cursor)) {
                cursor++;
            }
        }
    } else if (logcore_internal_path_is_sep(cursor[0])) {
        has_root = true;
        while (logcore_internal_path_is_sep(*cursor)) {
            cursor++;
        }
    }

    LogCorePathSegment *segments = NULL;
    size_t segment_count = 0;
    size_t segment_capacity = 0;
    bool tokens_ok = true;
    while (tokens_ok && *cursor != '\0') {
        while (logcore_internal_path_is_sep(*cursor)) {
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }
        const char *start = cursor;
        while (*cursor != '\0' && !logcore_internal_path_is_sep(*cursor)) {
            cursor++;
        }
        if (segment_count == segment_capacity) {
            const size_t new_capacity = (segment_capacity == 0U) ? 8U : (segment_capacity * 2U);
            LogCorePathSegment *new_segments = (LogCorePathSegment *)logcore_internal_alloc(new_capacity * sizeof(*new_segments));
            if (new_segments == NULL) {
                tokens_ok = false;
                break;
            }
            if (segment_count > 0U) {
                memcpy(new_segments, segments, segment_count * sizeof(*new_segments));
            }
            logcore_internal_free(segments);
            segments = new_segments;
            segment_capacity = new_capacity;
        }
        segments[segment_count].start = start;
        segments[segment_count].len = (size_t)(cursor - start);
        segment_count++;
    }

    char **stack = NULL;
    size_t stack_count = 0;
    size_t stack_capacity = 0;
    bool resolved = tokens_ok;
    for (size_t i = 0; resolved && i < segment_count; i++) {
        const char *seg = segments[i].start;
        const size_t seg_len = segments[i].len;
        if (seg_len == 1U && seg[0] == '.') {
            continue;
        }
        if (seg_len == 2U && seg[0] == '.' && seg[1] == '.') {
            if (stack_count > 0U) {
                logcore_internal_free(stack[stack_count - 1U]);
                stack_count--;
            }
            continue;
        }
        if (stack_count == stack_capacity) {
            const size_t new_capacity = (stack_capacity == 0U) ? 8U : (stack_capacity * 2U);
            char **new_stack = (char **)logcore_internal_alloc(new_capacity * sizeof(*new_stack));
            if (new_stack == NULL) {
                resolved = false;
                break;
            }
            if (stack_count > 0U) {
                memcpy(new_stack, stack, stack_count * sizeof(*new_stack));
            }
            logcore_internal_free(stack);
            stack = new_stack;
            stack_capacity = new_capacity;
        }
        const size_t seg_alloc_len = seg_len + 1U;
        char *seg_copy = (char *)logcore_internal_alloc(seg_alloc_len);
        if (seg_copy == NULL) {
            resolved = false;
            break;
        }
        memcpy(seg_copy, seg, seg_len);
        seg_copy[seg_len] = '\0';
        stack[stack_count] = seg_copy;
        stack_count++;
    }

    char *normalized = NULL;
    if (resolved) {
        size_t total = prefix_len + 1U;
        if (has_root || prefix_len == 0U) {
            total += 1U;
        }
        for (size_t i = 0; i < stack_count; i++) {
            total += strlen(stack[i]) + 1U;
        }
        normalized = (char *)logcore_internal_alloc(total);
        if (normalized != NULL) {
            size_t pos = 0U;
            if (prefix_len > 0U) {
                memcpy(normalized + pos, prefix, prefix_len);
                pos += prefix_len;
            }
            if (has_root || prefix_len == 0U) {
                normalized[pos++] = '/';
            }
            for (size_t i = 0; i < stack_count; i++) {
                const char *seg = stack[i];
                const size_t seg_len = strlen(seg);
                if (i > 0U) {
                    normalized[pos++] = '/';
                }
                memcpy(normalized + pos, seg, seg_len);
                pos += seg_len;
            }
            normalized[pos] = '\0';
        }
    }

    for (size_t i = 0; i < stack_count; i++) {
        logcore_internal_free(stack[i]);
    }
    logcore_internal_free(stack);
    logcore_internal_free(segments);
    logcore_internal_free(full);
    return normalized;
}

static LogStatus logcore_internal_file_context_release(LogCoreFileContext *ctx) {
    LogStatus status = LOG_STATUS_OK;
    if (ctx == NULL) {
        return LOG_STATUS_OK;
    }
    if (ctx->file != NULL) {
        if (fclose(ctx->file) != 0) {
            status = LOG_STATUS_PLATFORM_FAILURE;
        }
        ctx->file = NULL;
    }
    logcore_internal_reserved_paths_release(ctx->normalized_path);
    logcore_internal_free(ctx->normalized_path);
    const LogStatus mutex_destroy_status = logcore_platform_mutex_destroy(&ctx->mutex);
    if (mutex_destroy_status != LOG_STATUS_OK && status == LOG_STATUS_OK) {
        status = mutex_destroy_status;
    }
    logcore_internal_free(ctx);
    return status;
}

static LogStatus logcore_internal_file_write(void *user_data, const char *record, size_t record_size) {
    LogCoreFileContext *ctx = (LogCoreFileContext *)user_data;
    if (ctx == NULL || record == NULL || record_size == 0U || ctx->file == NULL) {
        return LOG_STATUS_INTERNAL_ERROR;
    }
    const LogStatus lock_status = logcore_platform_mutex_lock(&ctx->mutex);
    if (lock_status != LOG_STATUS_OK) {
        return lock_status;
    }
    LogStatus write_status = LOG_STATUS_INTERNAL_ERROR;
    if (fwrite(record, 1U, record_size, ctx->file) == record_size) {
        write_status = LOG_STATUS_OK;
    }
    LogStatus flush_status = LOG_STATUS_OK;
    if (write_status == LOG_STATUS_OK) {
        flush_status = (fflush(ctx->file) == 0) ? LOG_STATUS_OK : LOG_STATUS_INTERNAL_ERROR;
    }
    const LogStatus unlock_status = logcore_platform_mutex_unlock(&ctx->mutex);
    if (unlock_status != LOG_STATUS_OK) {
        return unlock_status;
    }
    if (write_status != LOG_STATUS_OK) {
        return write_status;
    }
    return flush_status;
}

static LogStatus logcore_internal_file_flush(void *user_data) {
    LogCoreFileContext *ctx = (LogCoreFileContext *)user_data;
    if (ctx == NULL || ctx->file == NULL) {
        return LOG_STATUS_INTERNAL_ERROR;
    }
    const LogStatus lock_status = logcore_platform_mutex_lock(&ctx->mutex);
    if (lock_status != LOG_STATUS_OK) {
        return lock_status;
    }
    const LogStatus flush_status = (fflush(ctx->file) == 0) ? LOG_STATUS_OK : LOG_STATUS_INTERNAL_ERROR;
    const LogStatus unlock_status = logcore_platform_mutex_unlock(&ctx->mutex);
    if (unlock_status != LOG_STATUS_OK) {
        return unlock_status;
    }
    return flush_status;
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
    LogStatus destroy_status = LOG_STATUS_OK;
    if (obj->type == LOG_SINK_TYPE_CONSOLE && obj->user_data != NULL) {
        logcore_internal_free(obj->user_data);
        obj->user_data = NULL;
    }
    if (obj->type == LOG_SINK_TYPE_FILE && obj->user_data != NULL) {
        destroy_status = logcore_internal_file_context_release((LogCoreFileContext *)obj->user_data);
        obj->user_data = NULL;
    }

    logcore_atomic_int_store(&obj->lifecycle_state, LOGCORE_SINK_LIFECYCLE_DESTROYED);
    if (destroy_status != LOG_STATUS_OK) {
        return destroy_status;
    }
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
    Sink *obj = *sink;
    if (obj->type != LOG_SINK_TYPE_FILE) {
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
    const LogStatus status = logcore_internal_file_context_release((LogCoreFileContext *)obj->user_data);
    logcore_internal_free(obj);
    *sink = NULL;
    return status;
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

    char *normalized = logcore_internal_normalize_path(path);
    if (normalized == NULL) {
        return LOG_STATUS_INVALID_ARGUMENT;
    }

    bool conflict = false;
    LogStatus reserve_status = logcore_internal_reserved_paths_reserve(normalized, &conflict);
    if (reserve_status != LOG_STATUS_OK) {
        logcore_internal_free(normalized);
        return reserve_status;
    }
    if (conflict) {
        logcore_internal_free(normalized);
        return LOG_STATUS_NOT_APPLICABLE;
    }

    FILE *file = NULL;
    if (append) {
        file = fopen(normalized, "ab");
    } else {
        file = fopen(normalized, "wb");
    }
    if (file == NULL) {
        logcore_internal_reserved_paths_release(normalized);
        logcore_internal_free(normalized);
        return LOG_STATUS_PLATFORM_FAILURE;
    }

    LogCoreFileContext *ctx = (LogCoreFileContext *)logcore_internal_alloc(sizeof(*ctx));
    if (ctx == NULL) {
        fclose(file);
        logcore_internal_reserved_paths_release(normalized);
        logcore_internal_free(normalized);
        return LOG_STATUS_OUT_OF_MEMORY;
    }
    ctx->file = file;
    ctx->normalized_path = normalized;
    const LogStatus mutex_status = logcore_platform_mutex_init(&ctx->mutex);
    if (mutex_status != LOG_STATUS_OK) {
        fclose(file);
        logcore_internal_reserved_paths_release(normalized);
        logcore_internal_free(normalized);
        logcore_internal_free(ctx);
        return mutex_status;
    }

    Sink *sink = (Sink *)logcore_internal_alloc(sizeof(*sink));
    if (sink == NULL) {
        logcore_internal_file_context_release(ctx);
        return LOG_STATUS_OUT_OF_MEMORY;
    }

    LogStatus status = logcore_internal_sink_init_base(sink, LOG_SINK_TYPE_FILE);
    if (status != LOG_STATUS_OK) {
        logcore_internal_file_context_release(ctx);
        logcore_internal_free(sink);
        return status;
    }

    sink->write = logcore_internal_file_write;
    sink->flush = logcore_internal_file_flush;
    sink->user_data = ctx;

    *out_sink = sink;
    return LOG_STATUS_OK;
}
