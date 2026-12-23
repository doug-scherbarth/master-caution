// test/test_horizon_app/test_horizon_app.c
// app_init()/app_tick() built with HORIZON_SERIAL=1, fed V-Speed ADS lines.
// Run: pio test -e host_horizon
#include <unity.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "alarm_engine.h"
#include "alarm_table.h"
#include "callout.h"
#include "channel_table.h"
#include "g3x.h"
#include "horizon_link.h"
#include "startup.h"
#include "hal.h"

extern uint32_t g_mock_now, mock_audio_len;
extern uint16_t mock_led_duty[4];
extern uint8_t  mock_play_log[];
extern int      mock_play_count, mock_stops;
extern char     mock_log[];
void hal_mock_reset(void);
void hal_mock_set_alarm(uint8_t ch, bool v);
void hal_mock_set_button(bool pressed);
void hal_mock_set_reset_cause(hal_reset_cause_t c);
void hal_mock_set_callouts_cfg(const char *text);
void hal_mock_rx(const char *p, size_t n);
bool mock_played(uint8_t wav);

#define TICK_MS   5u
#define FRAME_MS  70u
#define SETTING   30.42f
#define CLIP(id)  ((uint8_t)(CALLOUT_WAV_BASE + (id)))
#define ON        "enabled = yes\n"
#define ONLINE    CLIP(CO_AIR_DATA_BACK)
#define OFFLINE   CLIP(CO_AIR_DATA_LOST)
#define FLAPS_OS_ALARM 11      // row in ALARM_TABLE

static uint32_t s_next_frame;
static bool     s_odd;

void setUp(void) {
    hal_mock_reset();
    hal_mock_set_reset_cause(HAL_RESET_WATCHDOG);   // skip the lamp test
    s_next_frame = 0;
    s_odd = false;
}
void tearDown(void) {}

static void send_line(float ias_kt, float ind_ft, float fpm) {
    float palt = ind_ft - (g3x_indicated_ft(0, SETTING));
    char  l[64];
    snprintf(l, sizeof(l), "00000000+000+0000000%04d%+05d%+04d+00-0900%06d00",
             (int)lroundf(ias_kt / 0.194384f),
             (int)lroundf((s_odd ? palt : ind_ft) / 3.28084f),
             s_odd ? (int)lroundf(fpm / 6.0f) : 0, s_odd ? 1 : 0);
    TEST_ASSERT_EQUAL(49, strlen(l));
    uint8_t sum = 0;
    for (int i = 0; i < 49; i++) sum = (uint8_t)(sum + (uint8_t)l[i]);
    snprintf(l + 49, sizeof(l) - 49, "%02X\r\n", sum);
    hal_mock_rx(l, 53);
    s_odd = !s_odd;
}
static void idle(uint32_t ms) {      // no data on the line
    for (uint32_t end = g_mock_now + ms; g_mock_now < end; g_mock_now += TICK_MS) app_tick();
}
static void fly(float ias0, float ias1, float alt0, float alt1, uint32_t ms) {
    const uint32_t t0 = g_mock_now;
    if ((int32_t)(s_next_frame - g_mock_now) < 0) s_next_frame = g_mock_now;
    for (; g_mock_now < t0 + ms; g_mock_now += TICK_MS) {
        if ((int32_t)(g_mock_now - s_next_frame) >= 0) {
            float f = (float)(g_mock_now - t0) / (float)ms;
            send_line(ias0 + f * (ias1 - ias0), alt0 + f * (alt1 - alt0),
                      (alt1 - alt0) * 60000.0f / (float)ms);
            s_next_frame += FRAME_MS;
        }
        app_tick();
    }
}
static int count(uint8_t wav) {
    int n = 0;
    for (int i = 0; i < mock_play_count && i < 64; i++) n += mock_play_log[i] == wav;
    return n;
}
static int callouts_played(void) {        // flight callouts, not online/offline
    int n = 0;
    for (int i = 0; i < CO_AIR_DATA_LOST; i++) n += count(CLIP(i));
    return n;
}
static void assert_alarms_untouched(void) {
    for (uint8_t i = 0; i < ALARM_COUNT; i++)
        TEST_ASSERT_EQUAL(AS_INACTIVE, alarm_engine_runtime(i)->state);
    TEST_ASSERT_EQUAL(SEV_NONE, alarm_engine_max_active_severity());
    for (int i = 0; i < 3; i++) TEST_ASSERT_EQUAL(0, mock_led_duty[i]);
    TEST_ASSERT_NULL(strstr(mock_log, "ASSERT"));
}
static void takeoff(void) {
    fly(0, 0, 800, 800, 3000);
    fly(0, 70, 800, 800, 8000);
    fly(70, 100, 800, 1300, 15000);
}

void test_takeoff_callouts_leave_alarms_alone(void) {
    hal_mock_set_callouts_cfg(ON);
    app_init();
    takeoff();
    TEST_ASSERT_EQUAL(1, count(CLIP(CO_AIRSPEED_ALIVE)));
    TEST_ASSERT_EQUAL(1, count(CLIP(CO_ROTATE)));
    TEST_ASSERT_EQUAL(1, count(CLIP(CO_VY)));
    assert_alarms_untouched();
}
void test_button_does_nothing_to_a_callout(void) {
    hal_mock_set_callouts_cfg(ON);
    app_init();
    fly(0, 0, 800, 800, 2000);                   // "air data online" is over by now
    mock_audio_len = 2000;
    fly(0, 40, 800, 800, 2000);
    TEST_ASSERT_EQUAL(1, count(CLIP(CO_AIRSPEED_ALIVE)));
    hal_mock_set_button(true);  fly(40, 40, 800, 800, 200);
    hal_mock_set_button(false); fly(40, 40, 800, 800, 200);
    TEST_ASSERT_EQUAL(0, mock_stops);
    assert_alarms_untouched();
}
void test_alarm_preempts_callout(void) {
    hal_mock_set_callouts_cfg(ON);
    app_init();
    fly(0, 0, 800, 800, 2000);                   // "air data online" is over by now
    mock_audio_len = 3000;
    fly(0, 40, 800, 800, 2000);
    TEST_ASSERT_EQUAL(2, mock_play_count);
    TEST_ASSERT_EQUAL(CLIP(CO_AIRSPEED_ALIVE), mock_play_log[1]);
    hal_mock_set_alarm(CH_CO_DETECT, true);
    fly(40, 40, 800, 800, 600);                  // 500 ms debounce
    TEST_ASSERT_EQUAL(1, mock_stops);
    TEST_ASSERT_EQUAL(3, mock_play_count);
    TEST_ASSERT_EQUAL(WAV_CO, mock_play_log[2]);
    TEST_ASSERT_EQUAL(AS_PENDING_ACK, alarm_engine_runtime(0)->state);
}
void test_callout_expires_behind_alarm(void) {
    hal_mock_set_callouts_cfg(ON);
    app_init();
    fly(0, 0, 800, 800, 2000);
    mock_audio_len = 6000;
    hal_mock_set_alarm(CH_CO_DETECT, true);
    fly(0, 0, 800, 800, 700);
    TEST_ASSERT_EQUAL(1, count(WAV_CO));
    fly(0, 40, 800, 800, 2000);                  // "airspeed alive" due now
    fly(40, 40, 800, 800, 8000);
    TEST_ASSERT_EQUAL(0, callouts_played());
    TEST_ASSERT_EQUAL(0, mock_stops);
}
void test_no_callouts_during_startup(void) {
    hal_mock_set_reset_cause(HAL_RESET_POR);
    hal_mock_set_callouts_cfg(ON);
    app_init();
    fly(0, 0, 800, 800, 1000);
    fly(0, 40, 800, 800, 1000);
    TEST_ASSERT_TRUE(startup_active());
    fly(40, 40, 800, 800, 20000);
    TEST_ASSERT_FALSE(startup_active());
    TEST_ASSERT_EQUAL(0, count(CLIP(CO_AIRSPEED_ALIVE)));   // dropped, not saved
}
void test_feed_lost_and_back(void) {
    hal_mock_set_callouts_cfg(ON);
    app_init();
    fly(0, 0, 800, 800, 3000);
    TEST_ASSERT_EQUAL(1, count(ONLINE));
    idle(2500); TEST_ASSERT_EQUAL(0, count(OFFLINE));
    idle(3000); TEST_ASSERT_EQUAL(1, count(OFFLINE));
    hal_mock_set_alarm(CH_CO_DETECT, true);
    idle(1000); TEST_ASSERT_EQUAL(1, count(WAV_CO));        // alarms live without a feed
    fly(0, 0, 800, 800, 60000);
    TEST_ASSERT_EQUAL(2, count(ONLINE));
    TEST_ASSERT_EQUAL(1, count(OFFLINE));
}

// --- Startup wait for the Horizon --------------------------------------------

void test_link_online_soon_after_boot(void) {
    hal_mock_set_callouts_cfg(ON);
    app_init();
    fly(0, 0, 800, 800, 1200);
    TEST_ASSERT_EQUAL(1, count(ONLINE));
    fly(0, 0, 800, 800, 120000);                 // past link_wait_s
    TEST_ASSERT_EQUAL(1, count(ONLINE));
    TEST_ASSERT_EQUAL(0, count(OFFLINE));
}
void test_link_offline_then_late_online(void) {
    hal_mock_set_callouts_cfg("enabled = yes\nlink_wait_s = 20\n");
    app_init();
    idle(19900); TEST_ASSERT_EQUAL(0, mock_play_count);
    idle(200);   TEST_ASSERT_EQUAL(1, count(OFFLINE));
    idle(60000); TEST_ASSERT_EQUAL(1, count(OFFLINE));      // once only
    fly(0, 0, 800, 800, 3000);
    TEST_ASSERT_EQUAL(1, count(ONLINE));
    TEST_ASSERT_NOT_NULL(strstr(mock_log, "HORIZON: offline"));
    TEST_ASSERT_NOT_NULL(strstr(mock_log, "HORIZON: online"));
    assert_alarms_untouched();
}
void test_alarm_not_delayed_while_waiting(void) {
    hal_mock_set_callouts_cfg(ON);
    app_init();
    idle(5000);
    hal_mock_set_alarm(CH_CO_DETECT, true);
    idle(520);                                   // the 500 ms debounce and no more
    TEST_ASSERT_EQUAL(1, count(WAV_CO));
}
static int index_of(uint8_t wav) {
    for (int i = 0; i < mock_play_count; i++) if (mock_play_log[i] == wav) return i;
    return -1;
}
static void held_until_startup_ends(void) {
    hal_mock_set_reset_cause(HAL_RESET_POR);
    app_init();
    while (startup_active()) {
        TEST_ASSERT_EQUAL(-1, index_of(ONLINE));
        fly(0, 0, 800, 800, 100);
    }
    fly(0, 0, 800, 800, 1000);
    TEST_ASSERT_EQUAL(1, count(ONLINE));
    TEST_ASSERT_TRUE(index_of(ONLINE) > index_of(15));      // after the last tone
    TEST_ASSERT_EQUAL(0, mock_stops);                       // no tone was cut
}
void test_announcement_held_until_startup_ends(void) {
    hal_mock_set_callouts_cfg(ON);
    held_until_startup_ends();
}
void test_announcement_not_lost_behind_a_long_alarm(void) {
    hal_mock_set_callouts_cfg(ON);
    app_init();
    mock_audio_len = 15000;                      // longer than the clip's own ttl
    hal_mock_set_alarm(CH_CO_DETECT, true);
    idle(600);
    fly(0, 0, 800, 800, 14000);
    TEST_ASSERT_EQUAL(0, count(ONLINE));
    fly(0, 0, 800, 800, 3000);
    TEST_ASSERT_EQUAL(1, count(ONLINE));
}
void test_link_lost_during_startup_reports_only_latest(void) {
    hal_mock_set_reset_cause(HAL_RESET_POR);
    hal_mock_set_callouts_cfg(ON);
    app_init();
    fly(0, 0, 800, 800, 2000);                   // online...
    idle(20000);                                 // ...then silent before startup ends
    TEST_ASSERT_EQUAL(0, count(ONLINE));
    TEST_ASSERT_EQUAL(1, count(OFFLINE));
}
static void announces_with(const char *cfg) {
    hal_mock_set_callouts_cfg(cfg);
    app_init();
    idle(91000);              TEST_ASSERT_EQUAL(1, count(OFFLINE));
    fly(0, 0, 800, 800, 2000);  TEST_ASSERT_EQUAL(1, count(ONLINE));
    idle(5000);               TEST_ASSERT_EQUAL(2, count(OFFLINE));
    TEST_ASSERT_EQUAL(0, callouts_played());
}
void test_announces_with_missing_config(void)  { announces_with(NULL); }
void test_announces_with_disabled_config(void) { announces_with("enabled = no\n"); }
void test_announces_with_bad_config(void)      { announces_with("enabled = yes\nlost_s = 0\n"); }

void test_wait_survives_clock_wrap(void) {
    hal_mock_set_callouts_cfg(ON);
    g_mock_now = 0xFFFFFFFFu - 30000u;
    app_init();
    // idle() cannot cross the wrap
    for (int i = 0; i < 89900 / 5; i++) { app_tick(); g_mock_now += TICK_MS; }
    TEST_ASSERT_EQUAL(0, mock_play_count);
    for (int i = 0; i < 200 / 5; i++)   { app_tick(); g_mock_now += TICK_MS; }
    TEST_ASSERT_EQUAL(1, count(OFFLINE));
}

static void callouts_off_case(const char *cfg) {
    hal_mock_set_callouts_cfg(cfg);
    app_init();
    takeoff();
    idle(5000);
    TEST_ASSERT_EQUAL(0, callouts_played());
    assert_alarms_untouched();
    hal_mock_set_alarm(CH_CO_DETECT, true);
    idle(1000);
    TEST_ASSERT_EQUAL(1, count(WAV_CO));
}
void test_missing_config(void)  { callouts_off_case(NULL); }
void test_bad_config(void)      { callouts_off_case("enabled = yes\nvr_kt = oops\n"); }
void test_disabled_config(void) { callouts_off_case("enabled = 0\n"); }

static void flaps_case(const char *cfg, float slow, float fast) {
    hal_mock_set_callouts_cfg(cfg);
    app_init();
    hal_mock_set_alarm(CH_FLAPS_DEPLOYED, true);
    fly(slow, slow, 2000, 2000, 3000);
    TEST_ASSERT_EQUAL(0, count(WAV_FLAPS_OS));
    fly(slow, fast, 2000, 2000, 1500);
    fly(fast, fast, 2000, 2000, 8000);
    TEST_ASSERT_EQUAL(1, count(WAV_FLAPS_OS));
    TEST_ASSERT_EQUAL(0, count(CLIP(CO_FLAP_SPEED)));       // not said twice
    TEST_ASSERT_EQUAL(AS_PENDING_ACK, alarm_engine_runtime(FLAPS_OS_ALARM)->state);
}
void test_flaps_alarm_from_serial_airspeed(void) {
    flaps_case(ON "flap_line_wired = yes\nvfe_kt = 95\n", 90, 100);
}
void test_flaps_alarm_without_config_uses_placeholder(void) { flaps_case(NULL, 80, 92); }
void test_flaps_alarm_condition_clears_when_feed_stops(void) {
    flaps_case(NULL, 80, 92);
    idle(3000);
    TEST_ASSERT_EQUAL(AS_PENDING_ACK_CLEARED, alarm_engine_runtime(FLAPS_OS_ALARM)->state);
}
void test_garbage_on_the_line(void) {
    hal_mock_set_callouts_cfg(ON);
    app_init();
    char junk[53];
    for (unsigned i = 0; i < sizeof(junk); i++) junk[i] = (char)(i * 37 + 130);
    for (int i = 0; i < 200; i++) { hal_mock_rx(junk, sizeof(junk)); idle(20); }
    TEST_ASSERT_EQUAL(0, mock_play_count);       // still waiting
    assert_alarms_untouched();
}

void test_line_report_for_wiring_faults(void) {
    app_init();
    idle(5100);
    TEST_ASSERT_NOT_NULL(strstr(mock_log, "HORIZON: 0 bytes, 0 good, 0 bad, last:\r\n"));
    hal_mock_rx("\x01\xAB\n", 3);
    idle(5000);
    TEST_ASSERT_NOT_NULL(strstr(mock_log, "HORIZON: 3 bytes, 0 good, 1 bad, last: 01 AB 0A\r\n"));
    fly(0, 0, 800, 800, 2000);                   // online: the report stops
    size_t n = strlen(mock_log);
    fly(0, 0, 800, 800, 12000);
    TEST_ASSERT_EQUAL(n, strlen(mock_log));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_takeoff_callouts_leave_alarms_alone);
    RUN_TEST(test_button_does_nothing_to_a_callout);
    RUN_TEST(test_alarm_preempts_callout);
    RUN_TEST(test_callout_expires_behind_alarm);
    RUN_TEST(test_no_callouts_during_startup);
    RUN_TEST(test_feed_lost_and_back);
    RUN_TEST(test_link_online_soon_after_boot);
    RUN_TEST(test_link_offline_then_late_online);
    RUN_TEST(test_alarm_not_delayed_while_waiting);
    RUN_TEST(test_announcement_held_until_startup_ends);
    RUN_TEST(test_announcement_not_lost_behind_a_long_alarm);
    RUN_TEST(test_link_lost_during_startup_reports_only_latest);
    RUN_TEST(test_announces_with_missing_config);
    RUN_TEST(test_announces_with_disabled_config);
    RUN_TEST(test_announces_with_bad_config);
    RUN_TEST(test_wait_survives_clock_wrap);
    RUN_TEST(test_missing_config);
    RUN_TEST(test_bad_config);
    RUN_TEST(test_disabled_config);
    RUN_TEST(test_flaps_alarm_from_serial_airspeed);
    RUN_TEST(test_flaps_alarm_without_config_uses_placeholder);
    RUN_TEST(test_flaps_alarm_condition_clears_when_feed_stops);
    RUN_TEST(test_garbage_on_the_line);
    RUN_TEST(test_line_report_for_wiring_faults);
    return UNITY_END();
}
