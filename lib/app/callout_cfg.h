// lib/app/callout_cfg.h
// Parser for /CALLOUTS.CFG (used only with HORIZON_SERIAL=1).
//
// Callouts are on only if the file is present, says enabled = yes, and has no
// errors: one bad line turns them all off. Alarms never depend on this file,
// with one exception: vfe_kt also sets the flaps overspeed alarm's airspeed. A
// good vfe_kt is used even if callouts are off; otherwise the compiled
// placeholder applies.

#ifndef CALLOUT_CFG_H
#define CALLOUT_CFG_H

#include <stdbool.h>
#include "callout.h"

#define VFE_MIN_KT  50.0f
#define VFE_MAX_KT 150.0f

typedef struct {
    bool        enabled;           // final answer: speak callouts
    bool        flap_line_wired;   // FLAPS_DEPLOYED input is really connected
    bool        vfe_from_file;     // false: vfe_kt is the compiled placeholder
    float       vfe_kt;            // for the flaps overspeed alarm
    co_cfg_t    co;
    const char *why;               // reason callouts are off, or NULL
} callout_cfg_t;

void callout_cfg_parse(const char *text, callout_cfg_t *out);   // NULL = no file
void callout_cfg_load(callout_cfg_t *out);

#endif // CALLOUT_CFG_H
