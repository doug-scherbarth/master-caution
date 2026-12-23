// lib/hal/play_gate.h
//
// Turns the Teensy WAV player's status into a busy flag that is true from play()
// until the clip ends.
//
// The player reads the WAV header in its audio interrupt, a few ms after play().
// Until then isPlaying() is false, although the clip is on its way. Taking that as
// "finished" let the next clip cut it off. Header-only so host tests can use it.

#ifndef PLAY_GATE_H
#define PLAY_GATE_H

#include <stdint.h>
#include <stdbool.h>

// Longest wait for a clip to start. Normal is under 10 ms; the limit only matters
// if the player never gets going, so that it cannot hold up the next clip.
#define PLAY_GATE_START_MS 250u

typedef struct {
    bool     starting;
    uint32_t t0;
} play_gate_t;

// After play(). opened = the file was found.
static inline void play_gate_start(play_gate_t *g, uint32_t now_ms, bool opened) {
    g->starting = opened;
    g->t0       = now_ms;
}

static inline void play_gate_stop(play_gate_t *g) { g->starting = false; }

// playing / stopped: the player's isPlaying() and isStopped(). Both are false
// while it reads the header.
static inline bool play_gate_busy(play_gate_t *g, uint32_t now_ms, bool playing, bool stopped) {
    if (g->starting && (playing || stopped || (uint32_t)(now_ms - g->t0) >= PLAY_GATE_START_MS))
        g->starting = false;
    return playing || g->starting;
}

#endif // PLAY_GATE_H
