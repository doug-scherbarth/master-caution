// test/test_vfe_synth/test_vfe_synth.c
#include <unity.h>
#include "vfe_synth.h"

void setUp(void) { vfe_synth_init(87.0f); }
void tearDown(void) {}

void test_false_before_any_airspeed(void) {
    TEST_ASSERT_FALSE(vfe_synth_over(0));
    TEST_ASSERT_FALSE(vfe_synth_over(100000));
}
void test_trips_above_vfe_only(void) {
    vfe_synth_airspeed(87.0f, 100); TEST_ASSERT_FALSE(vfe_synth_over(100));
    vfe_synth_airspeed(87.5f, 200); TEST_ASSERT_TRUE(vfe_synth_over(200));
}
void test_hysteresis(void) {
    vfe_synth_airspeed(90.0f, 100);
    vfe_synth_airspeed(84.5f, 200); TEST_ASSERT_TRUE(vfe_synth_over(200));
    vfe_synth_airspeed(83.5f, 300); TEST_ASSERT_FALSE(vfe_synth_over(300));
    vfe_synth_airspeed(86.0f, 400); TEST_ASSERT_FALSE(vfe_synth_over(400));
}
void test_stale_reads_false_and_stays_false_until_new_data(void) {
    vfe_synth_airspeed(100.0f, 1000);
    TEST_ASSERT_TRUE(vfe_synth_over(1000 + VFE_STALE_MS));
    TEST_ASSERT_FALSE(vfe_synth_over(1001 + VFE_STALE_MS));
    vfe_synth_airspeed(86.0f, 3000); TEST_ASSERT_FALSE(vfe_synth_over(3000));
    vfe_synth_airspeed(88.0f, 3100); TEST_ASSERT_TRUE(vfe_synth_over(3100));
}
void test_clock_wrap(void) {
    vfe_synth_airspeed(100.0f, 0xFFFFFF00u);
    TEST_ASSERT_TRUE(vfe_synth_over(0x00000010u));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_false_before_any_airspeed);
    RUN_TEST(test_trips_above_vfe_only);
    RUN_TEST(test_hysteresis);
    RUN_TEST(test_stale_reads_false_and_stays_false_until_new_data);
    RUN_TEST(test_clock_wrap);
    return UNITY_END();
}
