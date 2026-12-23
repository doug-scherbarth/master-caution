// test/test_audio_overlap/test_audio_overlap.c
// No clip may cut off the one before it. Uses a mock that behaves like the
// Teensy player, which reports "not playing" while it reads the WAV header.
#include <unity.h>
#include "app.h"
#include "alarm_table.h"
#include "channel_table.h"
#include "play_gate.h"
#include "startup_tones.h"
#include "hal.h"

extern uint32_t g_mock_now, mock_len_ms, mock_play_at[];
extern uint8_t  mock_play_log[];
extern int      mock_play_count, mock_cut_off, mock_missing_wav;
extern bool     mock_old_busy_rule, mock_player_stuck;
void hal_mock_reset(void);
void hal_mock_set_alarm(uint8_t ch, bool v);
void hal_mock_set_button(bool pressed);
void hal_mock_set_reset_cause(hal_reset_cause_t c);

#ifndef OLD_RULE
#define OLD_RULE false      // build with -DOLD_RULE=true to see the original fault
#endif

void setUp(void) { hal_mock_reset(); mock_old_busy_rule = OLD_RULE; }
void tearDown(void) {}

static void run(uint32_t ms) {
    for (uint32_t end = g_mock_now + ms; g_mock_now < end; g_mock_now++) app_tick();
}
static void boot_quick(void) { hal_mock_set_reset_cause(HAL_RESET_WATCHDOG); app_init(); }

static void expect_play(int i, uint8_t wav) { TEST_ASSERT_EQUAL_UINT8(wav, mock_play_log[i]); }

static void two_alarms(void) {
    boot_quick();
    hal_mock_set_alarm(CH_PITOT_HEAT_FAIL, true);   // medium
    hal_mock_set_alarm(CH_CO_DETECT, true);         // high
    run(3000);
}

void test_two_alarms_play_in_full_highest_first(void) {
    two_alarms();
    TEST_ASSERT_EQUAL(2, mock_play_count);
    expect_play(0, WAV_CO);
    expect_play(1, WAV_PITOT);
    TEST_ASSERT_EQUAL(0, mock_cut_off);
    TEST_ASSERT_TRUE(mock_play_at[1] - mock_play_at[0] >= mock_len_ms);
}
static void expect_three_tones(void) {
    TEST_ASSERT_EQUAL(3, mock_play_count);
    expect_play(0, STARTUP_WAV_LO);
    expect_play(1, STARTUP_WAV_MID);
    expect_play(2, STARTUP_WAV_HI);
    TEST_ASSERT_EQUAL(0, mock_cut_off);
    TEST_ASSERT_TRUE(mock_play_at[1] - mock_play_at[0] >= mock_len_ms);
    TEST_ASSERT_TRUE(mock_play_at[2] - mock_play_at[1] >= mock_len_ms);
}
void test_startup_plays_three_whole_tones(void) {
    app_init();
    run(5000);
    expect_three_tones();
}
void test_test_mode_plays_three_whole_tones(void) {
    boot_quick();
    hal_mock_set_button(true);  run(3200);
    hal_mock_set_button(false); run(5000);
    expect_three_tones();
}
void test_missing_file_moves_on(void) {
    mock_missing_wav = STARTUP_WAV_MID;
    app_init();
    run(5000);
    TEST_ASSERT_EQUAL(3, mock_play_count);
    TEST_ASSERT_TRUE(mock_play_at[2] - mock_play_at[1] <= 2);
    TEST_ASSERT_EQUAL(0, mock_cut_off);
}
void test_player_that_never_starts_cannot_block_alarms(void) {
    mock_player_stuck = true;
    two_alarms();
    TEST_ASSERT_EQUAL(2, mock_play_count);
    TEST_ASSERT_TRUE(mock_play_at[1] - mock_play_at[0] <= PLAY_GATE_START_MS + 2);
}
void test_later_alarm_waits_for_the_first(void) {
    boot_quick();
    hal_mock_set_alarm(CH_PITOT_HEAT_FAIL, true);
    run(503);                                       // its clip is reading its header
    TEST_ASSERT_EQUAL(1, mock_play_count);
    hal_mock_set_alarm(CH_CO_DETECT, true);
    run(2000);
    TEST_ASSERT_EQUAL(2, mock_play_count);
    TEST_ASSERT_EQUAL(0, mock_cut_off);
}
// Shows that the mock reproduces the original fault.
void test_old_rule_cut_clips_off(void) {
    mock_old_busy_rule = true;
    app_init();
    run(5000);
    TEST_ASSERT_EQUAL(3, mock_play_count);
    TEST_ASSERT_EQUAL(2, mock_cut_off);             // only the last tone is heard
    TEST_ASSERT_TRUE(mock_play_at[2] - mock_play_at[0] <= 4);
}
void test_gate_stop_clears_starting(void) {
    play_gate_t g;
    play_gate_start(&g, 100, true);
    TEST_ASSERT_TRUE(play_gate_busy(&g, 101, false, false));
    play_gate_stop(&g);
    TEST_ASSERT_FALSE(play_gate_busy(&g, 102, false, false));
}
void test_gate_survives_clock_wrap(void) {
    play_gate_t g;
    play_gate_start(&g, 0xFFFFFFF0u, true);
    TEST_ASSERT_TRUE(play_gate_busy(&g, 0x00000010u, false, false));
    TEST_ASSERT_FALSE(play_gate_busy(&g, 0x00000100u, false, false));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_two_alarms_play_in_full_highest_first);
    RUN_TEST(test_startup_plays_three_whole_tones);
    RUN_TEST(test_test_mode_plays_three_whole_tones);
    RUN_TEST(test_missing_file_moves_on);
    RUN_TEST(test_player_that_never_starts_cannot_block_alarms);
    RUN_TEST(test_later_alarm_waits_for_the_first);
    RUN_TEST(test_old_rule_cut_clips_off);
    RUN_TEST(test_gate_stop_clears_starting);
    RUN_TEST(test_gate_survives_clock_wrap);
    return UNITY_END();
}
