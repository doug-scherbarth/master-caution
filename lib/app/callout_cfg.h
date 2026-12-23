// lib/app/callout_cfg.h
// Parser for /CALLOUTS.CFG (used only with HORIZON_SERIAL=1).
//
// Callouts are on only if the file is present, says enabled = yes, and has no
// errors: one bad line turns them all off. Alarms never depend on this file,
// with one exception: vfe_kt also sets the flaps overspeed alarm's airspeed. A
// good vfe_kt is used even if callouts are off; otherwise the compiled typical
// value applies. link_wait_s works the same way.

#ifndef CALLOUT_CFG_H
#define CALLOUT_CFG_H

#include <stdbool.h>
#include "callout.h"

#define VFE_MIN_KT  50.0f
#define VFE_MAX_KT 150.0f

#define LINK_WAIT_S_DEFAULT  90.0f   // the Horizon can boot far slower than this box
#define LINK_WAIT_S_MIN       5.0f
#define LINK_WAIT_S_MAX     300.0f

typedef struct {
    bool        enabled;           // final answer: speak callouts
    bool        flap_line_wired;   // FLAPS_DEPLOYED input is really connected
    bool        vfe_from_file;     // false: vfe_kt is the compiled typical value
    float       vfe_kt;            // for the flaps overspeed alarm
    float       link_wait_s;       // startup wait for Horizon data
    co_cfg_t    co;
    const char *why;               // reason callouts are off, or NULL
} callout_cfg_t;

void callout_cfg_parse(const char *text, callout_cfg_t *out);   // NULL = no file
void callout_cfg_load(callout_cfg_t *out);

#endif // CALLOUT_CFG_H
