// test/test_board_pins/test_board_pins.c
// Pin map for the build under test. Runs in both host (HORIZON_SERIAL=0) and
// host_horizon (HORIZON_SERIAL=1).
#include <unity.h>
#include "board_pins.h"
#include "channel_table.h"

static const uint8_t PINS[] = ALARM_PIN_LIST;

void setUp(void) {}
void tearDown(void) {}

void test_one_entry_per_channel(void) {
    TEST_ASSERT_EQUAL(CHANNEL_COUNT, sizeof(PINS));
}

void test_no_pin_used_twice(void) {
    for (unsigned i = 0; i < sizeof(PINS); i++)
        for (unsigned j = i + 1; j < sizeof(PINS); j++)
            TEST_ASSERT_TRUE(PINS[i] == PIN_NONE || PINS[i] != PINS[j]);
}

void test_map_for_this_build(void) {
#if HORIZON_SERIAL
    static const uint8_t want[] = { 0,1,5,6,8,9,11,12,14,15, 22, 17, PIN_NONE, 23 };
    for (unsigned i = 0; i < sizeof(PINS); i++)
        TEST_ASSERT_NOT_EQUAL(HORIZON_RX_PIN, PINS[i]);
#else
    static const uint8_t want[] = { 0,1,5,6,8,9,11,12,14,15, 16, 17, 22, 23 };   // v1.4
#endif
    TEST_ASSERT_EQUAL_UINT8_ARRAY(want, PINS, sizeof(want));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_one_entry_per_channel);
    RUN_TEST(test_no_pin_used_twice);
    RUN_TEST(test_map_for_this_build);
    return UNITY_END();
}
