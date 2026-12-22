// lib/app/callout_audio.c
#include "callout_audio.h"
#include "audio_queue.h"
#include "hal.h"

#define CAPACITY      8
// The Teensy player reports "not playing" until it has read the WAV header, a few
// ms after play(). Ignore busy for this long after a start, and wait this long
// after any alarm audio, so neither is mistaken for silence.
#define SETTLE_MS     100u
#define MAX_PLAY_MS   6000u   // no callout is this long: stop a bad file

typedef struct {
    uint8_t  wav_id;
    uint8_t  prio;
    uint16_t ttl_ms;
    uint32_t event_ms;
} entry_t;

static entry_t  g_q[CAPACITY];
static uint8_t  g_count;
static bool     g_playing;
static uint32_t g_started_ms;
static bool     g_settling;       // other audio seen; wait SETTLE_MS after it
static uint32_t g_other_ms;

void callout_audio_init(void) {
    g_count    = 0;
    g_playing  = false;
    g_settling = false;
}

bool callout_audio_playing(void) { return g_playing; }

static void remove_at(uint8_t i) {
    for (; i + 1u < g_count; i++) g_q[i] = g_q[i + 1u];   // keeps oldest first
    g_count--;
}

void callout_audio_push(uint8_t wav_id, uint8_t prio, uint16_t ttl_ms, uint32_t event_ms) {
    const entry_t e = { wav_id, prio, ttl_ms, event_ms };
    for (uint8_t i = 0; i < g_count; i++)
        if (g_q[i].wav_id == wav_id) { g_q[i] = e; return; }
    if (g_count == CAPACITY) {
        uint8_t low = 0;   // oldest of the lowest priority
        for (uint8_t i = 1; i < g_count; i++)
            if (g_q[i].prio < g_q[low].prio) low = i;
        if (g_q[low].prio > prio) return;
        remove_at(low);
    }
    g_q[g_count++] = e;
}

static void stop(void) {
    if (g_playing) hal_audio_stop();
    g_playing = false;
}

void callout_audio_discard(uint32_t now_ms) {
    stop();
    g_count    = 0;
    g_settling = true;
    g_other_ms = now_ms;
}

void callout_audio_tick(uint32_t now_ms) {
    for (uint8_t i = 0; i < g_count; )
        if ((uint32_t)(now_ms - g_q[i].event_ms) > g_q[i].ttl_ms) remove_at(i);
        else i++;

    if (!audio_queue_idle()) {
        stop();
        g_settling = true;
        g_other_ms = now_ms;
        return;
    }

    if (g_playing) {
        const uint32_t t = now_ms - g_started_ms;
        if (t < SETTLE_MS) return;
        if (t >= MAX_PLAY_MS) stop();
        else if (hal_audio_busy()) return;
        g_playing = false;
    } else if (hal_audio_busy()) {
        g_settling = true;           // someone else's audio
        g_other_ms = now_ms;
        return;
    }
    if (g_settling) {
        if ((uint32_t)(now_ms - g_other_ms) < SETTLE_MS) return;
        g_settling = false;
    }
    if (g_count == 0) return;

    uint8_t best = 0;
    for (uint8_t i = 1; i < g_count; i++)
        if (g_q[i].prio > g_q[best].prio) best = i;
    hal_audio_play(g_q[best].wav_id);
    g_playing    = true;
    g_started_ms = now_ms;
    remove_at(best);
}
