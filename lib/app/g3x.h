/* Garmin G3X "Text Out" attitude/air-data sentence: decode and encode.
 * 59 bytes at ~10 Hz, 115200 8N1.  Ref: G3X install manual 190-01115-01, table B-1. */
#ifndef G3X_H
#define G3X_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define G3X_AIR_LEN 59          /* including CR LF */

typedef struct {
    bool ias_ok, palt_ok, baro_ok, vs_ok, aoa_ok, nz_ok;
    float ias_kt;
    float palt_ft;
    float baro_inhg;
    float vs_fpm;
    float aoa_pct;              /* 0..99; 60 = warning threshold, 99 = stall */
    float nz_g;
} g3x_air_t;

typedef struct {
    char buf[G3X_AIR_LEN];
    uint8_t len;
    uint32_t good, bad;         /* frame counters */
} g3x_rx_t;

void g3x_init(g3x_rx_t *rx);
/* Feed one byte.  True when a checksummed air-data frame was written to *out. */
bool g3x_feed(g3x_rx_t *rx, uint8_t c, g3x_air_t *out);
/* Build a frame (for the simulator).  Fields whose _ok is false go out as '_'. */
size_t g3x_encode(const g3x_air_t *a, uint32_t t_ms, char out[G3X_AIR_LEN]);

/* What the altimeter reads for this pressure altitude and setting. */
float g3x_indicated_ft(float palt_ft, float baro_inhg);
/* The reverse: the setting that makes palt_ft read ind_ft. */
float g3x_setting_inhg(float palt_ft, float ind_ft);

#ifdef __cplusplus
}
#endif
#endif
