// lib/app/horizon_link.h
//
// Horizon "V-Speed ADS" serial line -> callout engine -> callout_audio, plus
// the airspeed for the flaps overspeed alarm. Used only with HORIZON_SERIAL=1.

#ifndef HORIZON_LINK_H
#define HORIZON_LINK_H

#include "types.h"

#define CALLOUT_WAV_BASE 16u   // WAV id = base + co_id_t; 13-15 are startup tones

void horizon_link_init(void);

// Every pass.
// flaps_deployed: the debounced FLAPS_DEPLOYED channel, ignored unless
//   /CALLOUTS.CFG says that line is wired.
// audio_free: false during startup and test mode. "Air data online/offline" is
//   held until it is true. It is spoken even with callouts off, because the
//   flaps overspeed alarm needs this feed.
void horizon_link_poll(uint32_t now_ms, bool flaps_deployed, bool audio_free);

// Replaces the AIRSPEED_OVER_VFE input. Works even when callouts are off.
bool horizon_link_over_vfe(uint32_t now_ms);

#endif // HORIZON_LINK_H
