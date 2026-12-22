// lib/app/vfe_synth.c
#include "vfe_synth.h"

static float    g_vfe_kt;
static bool     g_over;
static uint32_t g_last_ms;

void vfe_synth_init(float vfe_kt) {
    g_vfe_kt  = vfe_kt;
    g_over    = false;
    g_last_ms = 0;
}

void vfe_synth_airspeed(float ias_kt, uint32_t now_ms) {
    g_last_ms = now_ms;
    if (ias_kt > g_vfe_kt)                    g_over = true;
    else if (ias_kt < g_vfe_kt - VFE_HYST_KT) g_over = false;
}

bool vfe_synth_over(uint32_t now_ms) {
    if (g_over && (uint32_t)(now_ms - g_last_ms) > VFE_STALE_MS) g_over = false;
    return g_over;
}
