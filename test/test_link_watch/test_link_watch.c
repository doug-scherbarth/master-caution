// test/test_link_watch/test_link_watch.c
#include <unity.h>
#include <math.h>
#include "link_watch.h"

void setUp(void) { link_watch_init(0, 90000); }
void tearDown(void) {}

static void good(int n) { while (n--) link_watch_frame(true, 548, true, 0); }

void test_online_after_five(void) {
    good(4); TEST_ASSERT_EQUAL(LINK_WAITING, link_watch_state());
    good(1); TEST_ASSERT_EQUAL(LINK_ONLINE, link_watch_state());
}
void test_bad_line_restarts_count(void) {
    good(4); link_watch_bad_line();
    good(4); TEST_ASSERT_EQUAL(LINK_WAITING, link_watch_state());
    good(1); TEST_ASSERT_EQUAL(LINK_ONLINE, link_watch_state());
}
static void rejects(bool palt_ok, float palt, bool ias_ok, float ias) {
    link_watch_init(0, 90000);
    good(4);
    link_watch_frame(palt_ok, palt, ias_ok, ias);
    good(4); TEST_ASSERT_EQUAL(LINK_WAITING, link_watch_state());
}
void test_implausible_frames_restart_count(void) {
    rejects(true, -1501, true, 0);
    rejects(true, 30001, true, 0);
    rejects(true, 500, true, 251);
    rejects(true, 500, true, -1);
    rejects(true, NAN, true, 0);
    rejects(true, 500, true, NAN);
    rejects(false, 500, true, 0);
    rejects(true, 500, false, 0);
}
void test_limits_are_accepted(void) {
    for (int i = 0; i < 3; i++) link_watch_frame(true, -1500, true, 250);
    for (int i = 0; i < 2; i++) link_watch_frame(true, 30000, true, 0);
    TEST_ASSERT_EQUAL(LINK_ONLINE, link_watch_state());
}
void test_timeout_then_late_online(void) {
    link_watch_tick(89999); TEST_ASSERT_EQUAL(LINK_WAITING, link_watch_state());
    link_watch_tick(90000); TEST_ASSERT_EQUAL(LINK_OFFLINE, link_watch_state());
    good(5);                TEST_ASSERT_EQUAL(LINK_ONLINE, link_watch_state());
}
void test_online_is_final(void) {
    good(5);
    link_watch_bad_line();
    link_watch_tick(1000000);
    TEST_ASSERT_EQUAL(LINK_ONLINE, link_watch_state());
}
void test_clock_wrap(void) {
    link_watch_init(0xFFFFF000u, 90000);
    link_watch_tick(0x00000010u);
    TEST_ASSERT_EQUAL(LINK_WAITING, link_watch_state());
    link_watch_tick(0xFFFFF000u + 90000u);
    TEST_ASSERT_EQUAL(LINK_OFFLINE, link_watch_state());
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_online_after_five);
    RUN_TEST(test_bad_line_restarts_count);
    RUN_TEST(test_implausible_frames_restart_count);
    RUN_TEST(test_limits_are_accepted);
    RUN_TEST(test_timeout_then_late_online);
    RUN_TEST(test_online_is_final);
    RUN_TEST(test_clock_wrap);
    return UNITY_END();
}
