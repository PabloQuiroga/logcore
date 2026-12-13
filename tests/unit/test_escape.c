#include "internal/logcore_escape.h"
#include "unity.h"

#include <stddef.h>
#include <string.h>

void setUp(void) {
}
void tearDown(void) {
}

static void test_escape_backslash(void) {
    char out[8];
    size_t required = 0;
    const char in[] = {'A', '\\', 'B'};
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_internal_escape(in, sizeof(in), out, sizeof(out), &required));
    TEST_ASSERT_EQUAL_UINT(4U, (unsigned int)required);
    TEST_ASSERT_EQUAL_MEMORY("A\\\\B", out, 4);
}

static void test_escape_lf_cr_tab(void) {
    char out[8];
    size_t required = 0;
    const char in[] = {'\n', '\r', '\t'};
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_internal_escape(in, sizeof(in), out, sizeof(out), &required));
    TEST_ASSERT_EQUAL_UINT(6U, (unsigned int)required);
    TEST_ASSERT_EQUAL_MEMORY("\\n\\r\\t", out, 6);
}

static void test_escape_nul_internal(void) {
    char out[8];
    size_t required = 0;
    const char in[] = {'A', '\0', 'B'};
    /* 'B' is a hex digit, so semicolon is required after \x00. */
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_internal_escape(in, sizeof(in), out, sizeof(out), &required));
    TEST_ASSERT_EQUAL_UINT(7U, (unsigned int)required);
    TEST_ASSERT_EQUAL_MEMORY("A\\x00;B", out, 7);
}

static void test_escape_c0_and_del(void) {
    char out[16];
    size_t required = 0;
    const char in[] = {0x01, 0x1F, 0x7F};
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_internal_escape(in, sizeof(in), out, sizeof(out), &required));
    TEST_ASSERT_EQUAL_UINT(12U, (unsigned int)required);
    TEST_ASSERT_EQUAL_MEMORY("\\x01\\x1F\\x7F", out, 12);
}

static void test_preserves_printable_and_high_bytes(void) {
    char out[8];
    size_t required = 0;
    const char in[] = {'A', '~', (char)0x80, (char)0xFF};
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_internal_escape(in, sizeof(in), out, sizeof(out), &required));
    TEST_ASSERT_EQUAL_UINT(4U, (unsigned int)required);
    TEST_ASSERT_EQUAL_MEMORY(in, out, 4);
}

static void test_hex_escape_adds_semicolon_before_hex_digit(void) {
    char out[32];
    size_t required = 0;
    const char in[] = {0x01, 'A', 0x01, 'a', 0x01, '9', 0x01, 'F'};
    /* Each pair: \x01 (4) + ';' (1) + hex-digit char (1) = 6; total 24. */
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_internal_escape(in, sizeof(in), out, sizeof(out), &required));
    TEST_ASSERT_EQUAL_UINT(24U, (unsigned int)required);
    TEST_ASSERT_EQUAL_MEMORY("\\x01;A\\x01;a\\x01;9\\x01;F", out, 24);
}

static void test_hex_escape_omits_semicolon_before_non_hex(void) {
    char out[32];
    size_t required = 0;
    const char in[] = {0x01, 'G', 0x01, 'g', 0x01, '/', 0x01, ':'};
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_internal_escape(in, sizeof(in), out, sizeof(out), &required));
    TEST_ASSERT_EQUAL_UINT(20U, (unsigned int)required);
    TEST_ASSERT_EQUAL_MEMORY("\\x01G\\x01g\\x01/\\x01:", out, 20);
}

static void test_buffer_too_small_reports_required_without_partial_write(void) {
    char out[4] = {'X', 'X', 'X', 'X'};
    size_t required = 0;
    const char in[] = {'A', '\n', 'B'}; /* needs 4 bytes */
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_BUFFER_TOO_SMALL, logcore_internal_escape(in, sizeof(in), out, 3, &required));
    TEST_ASSERT_EQUAL_UINT(4U, (unsigned int)required);
    TEST_ASSERT_EQUAL_CHAR('X', out[0]);
}

static void test_empty_input(void) {
    char out[1] = {'X'};
    size_t required = 99;
    TEST_ASSERT_EQUAL_INT(LOG_STATUS_OK, logcore_internal_escape(NULL, 0, out, sizeof(out), &required));
    TEST_ASSERT_EQUAL_UINT(0U, (unsigned int)required);
    TEST_ASSERT_EQUAL_CHAR('X', out[0]);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_escape_backslash);
    RUN_TEST(test_escape_lf_cr_tab);
    RUN_TEST(test_escape_nul_internal);
    RUN_TEST(test_escape_c0_and_del);
    RUN_TEST(test_preserves_printable_and_high_bytes);
    RUN_TEST(test_hex_escape_adds_semicolon_before_hex_digit);
    RUN_TEST(test_hex_escape_omits_semicolon_before_non_hex);
    RUN_TEST(test_buffer_too_small_reports_required_without_partial_write);
    RUN_TEST(test_empty_input);
    return UNITY_END();
}
