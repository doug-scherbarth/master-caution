/* Dynon EFIS-D10A serial line, which GRT calls "V-Speed ADS".  53 bytes.
 * Horizon capture of 2026-12-22: 14.8 lines/s, status bit 0 alternating, so odd
 * lines carry pressure altitude and VSI, even ones displayed altitude and turn rate.
 * A pressure line returns a frame; its altimeter setting is worked out from the
 * displayed altitude just before it, good to about 0.01 inHg (1 m resolution).
 * Pitch, roll and heading are always zero, and a missing value is sent as zero. */
#ifndef D10A_H
#define D10A_H
#include "g3x.h"
#ifdef __cplusplus
extern "C" {
#endif
#define D10A_LEN 53             /* including CR LF */
#define D10A_FRAME_MS 135       /* between returned frames */
typedef struct {
    char buf[D10A_LEN];
    uint8_t len;                /* > D10A_LEN: overlong, wait for newline */
    bool disp_ok;               /* previous good line gave displayed altitude */
    float disp_ft;
    uint32_t good, bad, displayed;
} d10a_rx_t;
void d10a_init(d10a_rx_t *rx);
bool d10a_feed(d10a_rx_t *rx, uint8_t c, g3x_air_t *out);
#ifdef __cplusplus
}
#endif
#endif
