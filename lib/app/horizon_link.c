// lib/app/horizon_link.c
#include "horizon_link.h"
#include "callout.h"
#include "callout_audio.h"
#include "callout_cfg.h"
#include "d10a.h"
#include "link_watch.h"
#include "vfe_synth.h"
#include "hal.h"
#include <stdio.h>
#include <string.h>

#define BARO_MIN_INHG 27.5f
#define BARO_MAX_INHG 31.5f
#define MAX_READS     8     // bound the work in one pass
#define ANNOUNCE_TTL_MS 60000u   // outlasts any run of alarm audio
#define NONE          CO_COUNT
#define DIAG_MS       5000u      // line report period while not online

static callout_cfg_t g_cfg;
static d10a_rx_t     g_rx;
static co_t          g_co;
static co_id_t       g_pending;   // CO_AIR_DATA_BACK / _LOST waiting to be spoken
static co_id_t       g_said;      // the last one spoken
static uint32_t      g_bytes;     // received since boot
static uint8_t       g_last[16];  // the latest ones, a ring indexed by g_bytes
static uint32_t      g_diag_ms;

static void log_line(const char *text) {
    hal_log_write((const uint8_t *)text, strlen(text));
}

static void log_config(void) {
    char line[160];
    snprintf(line, sizeof(line), "CALLOUTS: %s%s%s; Vfe %d kt (%s)\r\n",
             g_cfg.enabled ? "on" : "off",
             g_cfg.why ? ", " : "", g_cfg.why ? g_cfg.why : "",
             (int)(g_cfg.vfe_kt + 0.5f),
             g_cfg.vfe_from_file ? "file" : "compiled default, NOT VERIFIED");
    log_line(line);
    snprintf(line, sizeof(line), "HORIZON: waiting up to %d s for data\r\n",
             (int)(g_cfg.link_wait_s + 0.5f));
    log_line(line);
}

// For wiring faults, on USB only. 0 bytes: no signal at the pin. Bytes but no good
// lines: wrong baud rate or inverted signal.
static void log_line_state(void) {
    char line[128];
    int  n = snprintf(line, sizeof(line), "HORIZON: %lu bytes, %lu good, %lu bad, last:",
                      (unsigned long)g_bytes, (unsigned long)g_rx.good, (unsigned long)g_rx.bad);
    const uint32_t have = g_bytes < sizeof(g_last) ? g_bytes : sizeof(g_last);
    for (uint32_t i = g_bytes - have; i != g_bytes; i++)
        n += snprintf(line + n, sizeof(line) - (size_t)n, " %02X", g_last[i % sizeof(g_last)]);
    snprintf(line + n, sizeof(line) - (size_t)n, "\r\n");
    log_line(line);
}

// Air data came or went. Only the latest news is kept, and never said twice.
static void announce(co_id_t id) {
    log_line(id == CO_AIR_DATA_BACK ? "HORIZON: online\r\n" : "HORIZON: offline\r\n");
    g_pending = (id == g_said) ? NONE : id;
    // Withdraw the opposite if it is still queued behind an alarm.
    callout_audio_cancel((uint8_t)(CALLOUT_WAV_BASE +
        (id == CO_AIR_DATA_BACK ? CO_AIR_DATA_LOST : CO_AIR_DATA_BACK)));
}

void horizon_link_init(void) {
    callout_cfg_load(&g_cfg);
    d10a_init(&g_rx);
    vfe_synth_init(g_cfg.vfe_kt);
    link_watch_init(hal_millis(), (uint32_t)(g_cfg.link_wait_s * 1000.0f));
    g_pending = g_said = NONE;
    g_bytes   = 0;
    g_diag_ms = hal_millis();
    log_config();
}

static void on_frame(const g3x_air_t *a, uint32_t now_ms, bool flaps_deployed) {
    if (a->ias_ok) vfe_synth_airspeed(a->ias_kt, now_ms);

    if (link_watch_state() != LINK_ONLINE) {
        link_watch_frame(a->palt_ok, a->palt_ft, a->ias_ok, a->ias_kt);
        if (link_watch_state() != LINK_ONLINE) return;
        // The engine starts here. With callouts off it still runs, on compiled
        // settings, for its lost/back events only.
        co_cfg_t defaults;
        co_defaults(&defaults);
        co_init(&g_co, g_cfg.enabled ? &g_cfg.co : &defaults);
        announce(CO_AIR_DATA_BACK);
    }

    co_input_t in = {0};
    in.ias_ok = a->ias_ok;
    in.ias_kt = a->ias_kt;
    in.vs_ok  = a->vs_ok;
    in.vs_fpm = a->vs_fpm;
    // Indicated altitude or none: never mix in raw pressure altitude.
    if (a->palt_ok && a->baro_ok &&
        a->baro_inhg >= BARO_MIN_INHG && a->baro_inhg <= BARO_MAX_INHG) {
        in.alt_ok    = true;
        in.alt_ft    = g3x_indicated_ft(a->palt_ft, a->baro_inhg);
        in.baro_inhg = a->baro_inhg;
    }
    // AOA is left out: the Horizon's value is not calibrated.
    in.flaps_ok  = g_cfg.flap_line_wired;
    in.flaps_pct = flaps_deployed ? 100.0f : 0.0f;
    co_update(&g_co, &in, now_ms);
}

void horizon_link_poll(uint32_t now_ms, bool flaps_deployed, bool audio_free) {
    uint8_t buf[64];
    for (int r = 0; r < MAX_READS; r++) {
        size_t n = hal_horizon_read(buf, sizeof(buf));
        for (size_t i = 0; i < n; i++) {
            g_last[g_bytes++ % sizeof(g_last)] = buf[i];
            const uint32_t bad = g_rx.bad;
            g3x_air_t a;
            if (d10a_feed(&g_rx, buf[i], &a)) on_frame(&a, now_ms, flaps_deployed);
            if (g_rx.bad != bad) link_watch_bad_line();
        }
        if (n < sizeof(buf)) break;
    }

    const link_state_t before = link_watch_state();
    link_watch_tick(now_ms);
    if (link_watch_state() != before) announce(CO_AIR_DATA_LOST);

    if (link_watch_state() == LINK_ONLINE) {
        co_tick(&g_co, now_ms);
        co_event_t ev;
        while (co_next(&g_co, &ev)) {
            if (ev.id == CO_AIR_DATA_LOST || ev.id == CO_AIR_DATA_BACK) { announce(ev.id); continue; }
            if (!g_cfg.enabled) continue;
            if (ev.id == CO_FLAP_SPEED) continue;   // the flaps overspeed alarm says it
            const co_desc_t *d = co_desc(ev.id);
            callout_audio_push((uint8_t)(CALLOUT_WAV_BASE + ev.id), (uint8_t)d->prio,
                               d->ttl_ms, ev.ms);
        }
    }

    if (link_watch_state() != LINK_ONLINE && (uint32_t)(now_ms - g_diag_ms) >= DIAG_MS) {
        g_diag_ms = now_ms;
        log_line_state();
    }

    if (g_pending != NONE && audio_free) {
        callout_audio_push((uint8_t)(CALLOUT_WAV_BASE + g_pending),
                           (uint8_t)co_desc(g_pending)->prio, ANNOUNCE_TTL_MS, now_ms);
        g_said    = g_pending;
        g_pending = NONE;
    }
}

bool horizon_link_over_vfe(uint32_t now_ms) { return vfe_synth_over(now_ms); }
