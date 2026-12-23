// test/test_callout_audio/hal_mock.c
// Player mock: busy from play() to the end of the clip; never busy for a missing
// file. (test_audio_overlap covers how the real HAL achieves that.)
#include "hal.h"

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
    return s_on && mock_now - s_t0 < mock_len_ms;
}
