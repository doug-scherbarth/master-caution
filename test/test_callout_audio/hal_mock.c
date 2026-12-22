// test/test_callout_audio/hal_mock.c
// Player mock. Like the Teensy player, busy() is false for a few ms after
// play(), and a missing file never becomes busy.
#include "hal.h"

#define PARSE_MS 5u

uint32_t mock_now;
uint32_t mock_len_ms;
bool     mock_clip_missing;
uint8_t  mock_log[64];
int      mock_plays, mock_stops;

static bool     s_on;
static uint32_t s_t0;

void hal_mock_reset(void) {
    mock_now = 0; mock_len_ms = 500; mock_clip_missing = false;
    mock_plays = mock_stops = 0; s_on = false;
}
void hal_audio_play(uint8_t wav) {
    if (mock_plays < 64) mock_log[mock_plays] = wav;
    mock_plays++;
    s_on = !mock_clip_missing;
    s_t0 = mock_now;
}
void hal_audio_stop(void) { mock_stops++; s_on = false; }
bool hal_audio_busy(void) {
    uint32_t t = mock_now - s_t0;
    return s_on && t >= PARSE_MS && t < mock_len_ms;
}
