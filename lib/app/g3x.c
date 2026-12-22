/* Altimeter conversions only.  The G3X sentence code stays in the desktop simulator. */
#include "g3x.h"
#include <math.h>

float g3x_indicated_ft(float palt, float baro)
{
    return palt + 145366.45f * (powf(baro / 29.92126f, 0.190263f) - 1.0f);
}

float g3x_setting_inhg(float palt, float ind)
{
    return 29.92126f * powf(1.0f + (ind - palt) / 145366.45f, 1.0f / 0.190263f);
}
