// lib/app/vfe_synth.h
//
// Stands in for the EFIS "airspeed over Vfe" discrete, using serial airspeed.
// Trips above Vfe, clears 3 kt below it, and reads false when airspeed is stale.

#ifndef VFE_SYNTH_H
#define VFE_SYNTH_H

#include "types.h"

#define VFE_HYST_KT   3.0f
#define VFE_STALE_MS  1000u   // about 7 missed frames

void vfe_synth_init(float vfe_kt);
void vfe_synth_airspeed(float ias_kt, uint32_t now_ms);   // each valid frame
bool vfe_synth_over(uint32_t now_ms);

#endif // VFE_SYNTH_H
