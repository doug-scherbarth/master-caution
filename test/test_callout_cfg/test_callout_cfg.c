// test/test_callout_cfg/test_callout_cfg.c
#include <unity.h>
#include <stdio.h>
#include "callout_cfg.h"
#include "hal.h"

extern hal_sd_status_t mock_sd_status;
extern const char     *mock_sd_text;

static callout_cfg_t c;

void setUp(void) { mock_sd_status = HAL_SD_NOT_FOUND; mock_sd_text = ""; }
void tearDown(void) {}

static void expect_off(const char *text) {
    callout_cfg_parse(text, &c);
    TEST_ASSERT_FALSE_MESSAGE(c.enabled, text);
    TEST_ASSERT_NOT_NULL(c.why);
}

void test_missing_file_is_off_with_placeholder_vfe(void) {
    callout_cfg_load(&c);
    TEST_ASSERT_FALSE(c.enabled);
    TEST_ASSERT_FALSE(c.vfe_from_file);
    TEST_ASSERT_EQUAL_FLOAT(87.0f, c.vfe_kt);
    TEST_ASSERT_FALSE(c.flap_line_wired);
}
void test_unreadable_file_is_off(void) {
    mock_sd_status = HAL_SD_IO_ERROR; callout_cfg_load(&c);
    TEST_ASSERT_FALSE(c.enabled);
    mock_sd_status = HAL_SD_TOO_BIG;  callout_cfg_load(&c);
    TEST_ASSERT_FALSE(c.enabled);
}
void test_enabled_file(void) {
    mock_sd_status = HAL_SD_OK;
    mock_sd_text   = "; note\r\n  Enabled = YES ; on\r\nvfe_kt=95 # x\r\nvr_kt = 60\r\n";
    callout_cfg_load(&c);
    TEST_ASSERT_TRUE(c.enabled);
    TEST_ASSERT_NULL(c.why);
    TEST_ASSERT_TRUE(c.vfe_from_file);
    TEST_ASSERT_EQUAL_FLOAT(95.0f, c.vfe_kt);
    TEST_ASSERT_EQUAL_FLOAT(60.0f, c.co.vr_kt);
    TEST_ASSERT_FALSE(c.flap_line_wired);      // default
}
void test_enabled_must_be_said(void) {
    expect_off("");
    expect_off("vr_kt = 55\n");
    expect_off("enabled = 0\n");
}
void test_any_error_turns_callouts_off(void) {
    expect_off("enabled = yes\nvrr_kt = 55\n");         // unknown key
    expect_off("enabled = yes\nvr_kt = fast\n");        // not a number
    expect_off("enabled = yes\nvr_kt = 55kt\n");        // trailing junk
    expect_off("enabled = yes\nvr_kt = nan\n");
    expect_off("enabled = yes\nvr_kt = \n");
    expect_off("enabled = yes\nvr_kt 55\n");            // no '='
    expect_off("enabled = maybe\n");
    expect_off("enabled = yes\nvr_kt = 80\n");          // above climb_min_kt
    expect_off("enabled = yes\naoa_warn_pct = 60\n");   // AOA stays off
}
void test_good_vfe_survives_callouts_off(void) {
    expect_off("enabled = no\nvfe_kt = 95\n");
    TEST_ASSERT_EQUAL_FLOAT(95.0f, c.vfe_kt);
    expect_off("vfe_kt = 96\nnonsense = 1\n");
    TEST_ASSERT_EQUAL_FLOAT(96.0f, c.vfe_kt);
}
void test_bad_vfe_falls_back_to_placeholder(void) {
    expect_off("enabled = yes\nvfe_kt = 0\n");
    TEST_ASSERT_EQUAL_FLOAT(87.0f, c.vfe_kt);
    expect_off("enabled = yes\nvfe_kt = 900\n");
    TEST_ASSERT_EQUAL_FLOAT(87.0f, c.vfe_kt);
    TEST_ASSERT_FALSE(c.vfe_from_file);
}
void test_flap_line_key(void) {
    callout_cfg_parse("enabled = yes\nflap_line_wired = yes\n", &c);
    TEST_ASSERT_TRUE(c.enabled);
    TEST_ASSERT_TRUE(c.flap_line_wired);
}
void test_link_wait(void) {
    callout_cfg_parse(NULL, &c);                          TEST_ASSERT_EQUAL_FLOAT(90, c.link_wait_s);
    callout_cfg_parse("enabled=yes\nlink_wait_s=5\n", &c); TEST_ASSERT_TRUE(c.enabled);
    TEST_ASSERT_EQUAL_FLOAT(5, c.link_wait_s);
    expect_off("enabled=no\nlink_wait_s=300\n");          TEST_ASSERT_EQUAL_FLOAT(300, c.link_wait_s);
    expect_off("enabled=yes\nlink_wait_s=4\n");           TEST_ASSERT_EQUAL_FLOAT(90, c.link_wait_s);
    expect_off("enabled=yes\nlink_wait_s=301\n");         TEST_ASSERT_EQUAL_FLOAT(90, c.link_wait_s);
}
// The shipped example must parse, and must be off until its speeds are checked.
void test_example_file(void) {
    static char buf[4096];
    FILE *f = fopen("CALLOUTS.CFG", "rb");
    TEST_ASSERT_NOT_NULL(f);
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = '\0';
    TEST_ASSERT_TRUE(n < sizeof(buf) - 1);
    callout_cfg_parse(buf, &c);
    TEST_ASSERT_EQUAL_STRING("enabled = no", c.why);      // i.e. no errors
    co_cfg_t d; co_defaults(&d);                          // file and firmware agree
    TEST_ASSERT_EQUAL_MEMORY(&d, &c.co, sizeof(d));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_missing_file_is_off_with_placeholder_vfe);
    RUN_TEST(test_unreadable_file_is_off);
    RUN_TEST(test_enabled_file);
    RUN_TEST(test_enabled_must_be_said);
    RUN_TEST(test_any_error_turns_callouts_off);
    RUN_TEST(test_good_vfe_survives_callouts_off);
    RUN_TEST(test_bad_vfe_falls_back_to_placeholder);
    RUN_TEST(test_flap_line_key);
    RUN_TEST(test_link_wait);
    RUN_TEST(test_example_file);
    return UNITY_END();
}
