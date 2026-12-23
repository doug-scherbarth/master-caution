// lib/app/callout_audio.c
#include "callout_audio.h"
#include "audio_queue.h"
#include "hal.h"

#define CAPACITY      8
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

void callout_audio_init(void) {
    g_count   = 0;
    g_playing = false;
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

void callout_audio_cancel(uint8_t wav_id) {
    for (uint8_t i = 0; i < g_count; )
        if (g_q[i].wav_id == wav_id) remove_at(i);
        else i++;
}

static void stop(void) {
    if (g_playing) hal_audio_stop();
    g_playing = false;
}

void callout_audio_discard(void) {
    stop();
    g_count = 0;
}

void callout_audio_tick(uint32_t now_ms) {
    for (uint8_t i = 0; i < g_count; )
        if ((uint32_t)(now_ms - g_q[i].event_ms) > g_q[i].ttl_ms) remove_at(i);
        else i++;

    if (!audio_queue_idle()) {
        stop();
        return;
    }

    if (g_playing && (uint32_t)(now_ms - g_started_ms) >= MAX_PLAY_MS) stop();
    if (hal_audio_busy()) return;    // this callout, or someone else's audio
    g_playing = false;
    if (g_count == 0) return;

    uint8_t best = 0;
    for (uint8_t i = 1; i < g_count; i++)
        if (g_q[i].prio > g_q[best].prio) best = i;
    hal_audio_play(g_q[best].wav_id);
    g_playing    = true;
    g_started_ms = now_ms;
    remove_at(best);
}
