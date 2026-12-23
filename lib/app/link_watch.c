// lib/app/link_watch.c
#include "link_watch.h"

static link_state_t g_state;
static uint8_t      g_good;
static uint32_t     g_t0, g_wait_ms;

void link_watch_init(uint32_t now_ms, uint32_t wait_ms) {
    g_state   = LINK_WAITING;
    g_good    = 0;
    g_t0      = now_ms;
    g_wait_ms = wait_ms;
}

void link_watch_bad_line(void) { g_good = 0; }

void link_watch_frame(bool palt_ok, float palt_ft, bool ias_ok, float ias_kt) {
    if (g_state == LINK_ONLINE) return;
    // Written so that a NaN fails.
    const bool good = palt_ok && palt_ft >= -1500.0f && palt_ft <= 30000.0f &&
                      ias_ok  && ias_kt  >= 0.0f     && ias_kt  <= 250.0f;
    g_good = good ? (uint8_t)(g_good + 1u) : 0u;
    if (g_good >= LINK_GOOD_FRAMES) g_state = LINK_ONLINE;
}

void link_watch_tick(uint32_t now_ms) {
    if (g_state == LINK_WAITING && (uint32_t)(now_ms - g_t0) >= g_wait_ms)
        g_state = LINK_OFFLINE;
}

link_state_t link_watch_state(void) { return g_state; }
