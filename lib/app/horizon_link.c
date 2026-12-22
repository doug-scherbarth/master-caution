// lib/app/horizon_link.c
#include "horizon_link.h"
#include "callout.h"
#include "callout_audio.h"
#include "callout_cfg.h"
#include "d10a.h"
#include "vfe_synth.h"
#include "hal.h"
#include <stdio.h>

#define BARO_MIN_INHG 27.5f
#define BARO_MAX_INHG 31.5f
#define MAX_READS     8     // bound the work in one pass

static callout_cfg_t g_cfg;
static d10a_rx_t     g_rx;
static co_t          g_co;

static void log_config(void) {
    char line[120];
    int  n = snprintf(line, sizeof(line), "CALLOUTS: %s%s%s; Vfe %d kt (%s)\r\n",
                      g_cfg.enabled ? "on" : "off",
                      g_cfg.why ? ", " : "", g_cfg.why ? g_cfg.why : "",
                      (int)(g_cfg.vfe_kt + 0.5f),
                      g_cfg.vfe_from_file ? "file" : "PLACEHOLDER");
    if (n > 0) {
        if (n >= (int)sizeof(line)) n = (int)sizeof(line) - 1;
        hal_log_write((const uint8_t *)line, (size_t)n);
    }
}

void horizon_link_init(void) {
    callout_cfg_load(&g_cfg);
    d10a_init(&g_rx);
    co_init(&g_co, &g_cfg.co);
    vfe_synth_init(g_cfg.vfe_kt);
    log_config();
}

static void on_frame(const g3x_air_t *a, uint32_t now_ms, bool flaps_deployed) {
    if (a->ias_ok) vfe_synth_airspeed(a->ias_kt, now_ms);
    if (!g_cfg.enabled) return;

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

void horizon_link_poll(uint32_t now_ms, bool flaps_deployed) {
    uint8_t buf[64];
    for (int r = 0; r < MAX_READS; r++) {
        size_t n = hal_horizon_read(buf, sizeof(buf));
        for (size_t i = 0; i < n; i++) {
            g3x_air_t a;
            if (d10a_feed(&g_rx, buf[i], &a)) on_frame(&a, now_ms, flaps_deployed);
        }
        if (n < sizeof(buf)) break;
    }
    if (!g_cfg.enabled) return;

    co_tick(&g_co, now_ms);
    co_event_t ev;
    while (co_next(&g_co, &ev)) {
        if (ev.id == CO_FLAP_SPEED) continue;   // the flaps overspeed alarm says it
        const co_desc_t *d = co_desc(ev.id);
        callout_audio_push((uint8_t)(CALLOUT_WAV_BASE + ev.id), (uint8_t)d->prio,
                           d->ttl_ms, ev.ms);
    }
}

bool horizon_link_over_vfe(uint32_t now_ms) { return vfe_synth_over(now_ms); }
