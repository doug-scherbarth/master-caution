// test/test_callout_audio/test_callout_audio.c
// callout_audio against the real alarm audio_queue.
#include <unity.h>
#include "audio_queue.h"
#include "callout_audio.h"

extern uint32_t mock_now, mock_len_ms;
extern bool     mock_clip_missing;
extern uint8_t  mock_log[];
extern int      mock_plays, mock_stops;
void hal_mock_reset(void);

#define ALARM 3
#define A     16
#define B     17
#define C     18

void setUp(void) { hal_mock_reset(); audio_queue_init(); callout_audio_init(); }
void tearDown(void) {}

static void run(uint32_t ms) {     // same order as app_tick()
    for (uint32_t end = mock_now + ms; mock_now < end; mock_now++) {
        callout_audio_tick(mock_now);
        audio_queue_tick(mock_now);
    }
}
static void push(uint8_t wav, uint8_t prio, uint16_t ttl) { callout_audio_push(wav, prio, ttl, mock_now); }

void test_plays_once_when_quiet(void) {
    push(A, 0, 1000);
    run(2000);
    TEST_ASSERT_EQUAL(1, mock_plays);
    TEST_ASSERT_EQUAL(A, mock_log[0]);
    TEST_ASSERT_FALSE(callout_audio_playing());
}
void test_callouts_do_not_cut_each_other_off(void) {
    push(A, 0, 5000); push(B, 2, 5000);      // B outranks A but arrives together
    run(1);
    TEST_ASSERT_EQUAL(B, mock_log[0]);
    run(450);
    TEST_ASSERT_EQUAL(1, mock_plays);        // B still speaking
    run(600);
    TEST_ASSERT_EQUAL(2, mock_plays);
    TEST_ASSERT_EQUAL(0, mock_stops);
}
void test_priority_then_oldest(void) {
    push(A, 1, 5000); push(B, 1, 5000); push(C, 2, 5000);
    run(3000);
    TEST_ASSERT_EQUAL(C, mock_log[0]);
    TEST_ASSERT_EQUAL(A, mock_log[1]);
    TEST_ASSERT_EQUAL(B, mock_log[2]);
}
void test_yields_to_alarm_already_playing(void) {
    audio_queue_push(ALARM, SEV_LOW);
    run(50);
    push(A, 2, 5000);
    run(300);
    TEST_ASSERT_EQUAL(1, mock_plays);        // alarm still speaking, not cut off
    run(1000);
    TEST_ASSERT_EQUAL(2, mock_plays);
    TEST_ASSERT_EQUAL(A, mock_log[1]);
    TEST_ASSERT_EQUAL(0, mock_stops);
}
void test_pending_alarm_goes_first(void) {
    push(A, 2, 5000);
    audio_queue_push(ALARM, SEV_LOW);
    run(1);
    TEST_ASSERT_EQUAL(ALARM, mock_log[0]);
}
void test_alarm_preempts_callout_same_pass(void) {
    push(A, 2, 5000);
    run(200);
    TEST_ASSERT_TRUE(callout_audio_playing());
    audio_queue_push(ALARM, SEV_LOW);
    run(1);
    TEST_ASSERT_EQUAL(1, mock_stops);
    TEST_ASSERT_EQUAL(2, mock_plays);
    TEST_ASSERT_EQUAL(ALARM, mock_log[1]);
    run(3000);
    TEST_ASSERT_EQUAL(2, mock_plays);        // callout not resumed
    TEST_ASSERT_EQUAL(1, mock_stops);        // alarm not stopped
}
void test_ttl_expires_behind_alarm(void) {
    mock_len_ms = 2000;
    audio_queue_push(ALARM, SEV_HIGH);
    run(10);
    push(A, 2, 1000);
    run(5000);
    TEST_ASSERT_EQUAL(1, mock_plays);
}
void test_missing_clip_holds_nothing_up(void) {
    mock_clip_missing = true;
    push(A, 0, 5000);
    run(10);
    audio_queue_push(ALARM, SEV_LOW);
    run(1);
    TEST_ASSERT_EQUAL(ALARM, mock_log[1]);
    push(B, 0, 5000);
    run(500);
    TEST_ASSERT_EQUAL(B, mock_log[2]);
}
void test_endless_clip_is_stopped(void) {
    mock_len_ms = 1000000;
    push(A, 0, 1000);
    run(7000);
    TEST_ASSERT_EQUAL(1, mock_stops);
    TEST_ASSERT_FALSE(callout_audio_playing());
}
void test_discard(void) {
    push(A, 0, 5000); push(B, 0, 5000);
    run(200);
    callout_audio_discard(mock_now);
    run(3000);
    TEST_ASSERT_EQUAL(1, mock_plays);
    TEST_ASSERT_EQUAL(1, mock_stops);
}
void test_repeat_is_refreshed_not_doubled(void) {
    audio_queue_push(ALARM, SEV_LOW);
    run(1);
    push(A, 0, 5000); push(A, 0, 5000);
    run(3000);
    TEST_ASSERT_EQUAL(2, mock_plays);
}
void test_full_queue_keeps_the_important(void) {
    audio_queue_push(ALARM, SEV_LOW);
    run(1);
    for (uint8_t i = 0; i < 8; i++) push((uint8_t)(20 + i), 1, 60000);
    push(A, 0, 60000);                        // less important: refused
    push(B, 2, 60000);                        // more important: replaces the oldest
    run(20000);
    TEST_ASSERT_EQUAL(9, mock_plays);
    TEST_ASSERT_EQUAL(B, mock_log[1]);
    TEST_ASSERT_EQUAL(21, mock_log[2]);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_plays_once_when_quiet);
    RUN_TEST(test_callouts_do_not_cut_each_other_off);
    RUN_TEST(test_priority_then_oldest);
    RUN_TEST(test_yields_to_alarm_already_playing);
    RUN_TEST(test_pending_alarm_goes_first);
    RUN_TEST(test_alarm_preempts_callout_same_pass);
    RUN_TEST(test_ttl_expires_behind_alarm);
    RUN_TEST(test_missing_clip_holds_nothing_up);
    RUN_TEST(test_endless_clip_is_stopped);
    RUN_TEST(test_discard);
    RUN_TEST(test_repeat_is_refreshed_not_doubled);
    RUN_TEST(test_full_queue_keeps_the_important);
    return UNITY_END();
}
