#include "internal/logcore_record.h"
#include "unity.h"

#include <stddef.h>
#include <string.h>

/* RF-009 — fixed record format. */

void setUp(void) {
}
void tearDown(void) {
}

static void test_format_with_name(void) {
    char out[128];
    size_t req = 0;
    const LogStatus st = logcore_internal_record_format(
        "2026-11-23T08:15:30.125Z",
        LOG_LEVEL_INFO,
        "network",
        7,
        "Connection established",
        22,
        out,
        sizeof(out),
        &req);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, st);
    TEST_ASSERT_EQUAL_STRING(
        "2026-11-23T08:15:30.125Z [INFO] [network] Connection established\n",
        out);
    TEST_ASSERT_EQUAL_UINT64((unsigned long long)strlen(out) + 1U, (unsigned long long)req);
}

static void test_format_without_name(void) {
    char out[128];
    size_t req = 0;
    const LogStatus st = logcore_internal_record_format(
        "2026-11-23T08:15:30.125Z",
        LOG_LEVEL_WARN,
        NULL,
        0,
        "hello",
        5,
        out,
        sizeof(out),
        &req);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, st);
    TEST_ASSERT_EQUAL_STRING("2026-11-23T08:15:30.125Z [WARN] hello\n", out);
    TEST_ASSERT_EQUAL_UINT64((unsigned long long)strlen(out) + 1U, (unsigned long long)req);
}

static void test_format_escapes_name_and_message(void) {
    char out[256];
    const char name[] = "net\nwork";
    const char msg[] = "a\tb\\c\r";
    const LogStatus st = logcore_internal_record_format(
        "2026-11-23T08:15:30.125Z",
        LOG_LEVEL_ERROR,
        name,
        8,
        msg,
        6,
        out,
        sizeof(out),
        NULL);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, st);
    TEST_ASSERT_EQUAL_STRING(
        "2026-11-23T08:15:30.125Z [ERROR] [net\\nwork] a\\tb\\\\c\\r\n",
        out);
}

static void test_format_preserves_high_bytes_and_nul_escape(void) {
    char out[256];
    const char name[] = {'n', (char)0x80, 'm', '\0'};
    const char msg[] = {'o', 'k', (char)0xFF, (char)0x00, '!'};
    const LogStatus st = logcore_internal_record_format(
        "2026-11-23T08:15:30.125Z",
        LOG_LEVEL_DEBUG,
        name,
        3,
        msg,
        5,
        out,
        sizeof(out),
        NULL);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, st);
    TEST_ASSERT_EQUAL_STRING(
        "2026-11-23T08:15:30.125Z [DEBUG] [n\x80m] ok\xFF\\x00!\n",
        out);
}

static void test_format_buffer_too_small_no_partial_write(void) {
    char out[32];
    size_t req = 0;
    memset(out, 'X', sizeof(out));
    const LogStatus st = logcore_internal_record_format(
        "2026-11-23T08:15:30.125Z",
        LOG_LEVEL_INFO,
        "network",
        7,
        "Connection established",
        22,
        out,
        sizeof(out),
        &req);
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_BUFFER_TOO_SMALL, st);
    TEST_ASSERT_EQUAL_CHAR('X', out[0]); /* no partial write */
    TEST_ASSERT_TRUE(req > sizeof(out));
}

static void test_format_invalid_args(void) {
    char out[64];
    size_t req = 0;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT,
                          logcore_internal_record_format(NULL, LOG_LEVEL_INFO, NULL, 0, "m", 1, out, sizeof(out), &req));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT,
                          logcore_internal_record_format("2026-11-23T08:15:30.125Z", (LogLevel)99, NULL, 0, "m", 1, out, sizeof(out), &req));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT,
                          logcore_internal_record_format("2026-11-23T08:15:30.125Z", LOG_LEVEL_INFO, NULL, 0, NULL, 1, out, sizeof(out), &req));
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_INVALID_ARGUMENT,
                          logcore_internal_record_format("2026-11-23T08:15:30.125Z", LOG_LEVEL_INFO, NULL, 0, "m", 1, NULL, sizeof(out), &req));
}

static void test_format_all_levels(void) {
    char out[128];
    struct {
        LogLevel level;
        const char *name;
    } cases[] = {
        {LOG_LEVEL_TRACE, "TRACE"},
        {LOG_LEVEL_DEBUG, "DEBUG"},
        {LOG_LEVEL_INFO, "INFO"},
        {LOG_LEVEL_WARN, "WARN"},
        {LOG_LEVEL_ERROR, "ERROR"},
        {LOG_LEVEL_FATAL, "FATAL"},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        const LogStatus st = logcore_internal_record_format(
            "2026-11-23T08:15:30.125Z", cases[i].level, NULL, 0, "x", 1, out, sizeof(out), NULL);
        TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, st);
        TEST_ASSERT_NOT_NULL(strstr(out, cases[i].name));
    }
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_format_with_name);
    RUN_TEST(test_format_without_name);
    RUN_TEST(test_format_escapes_name_and_message);
    RUN_TEST(test_format_preserves_high_bytes_and_nul_escape);
    RUN_TEST(test_format_buffer_too_small_no_partial_write);
    RUN_TEST(test_format_invalid_args);
    RUN_TEST(test_format_all_levels);
    return UNITY_END();
}
