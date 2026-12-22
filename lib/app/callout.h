/* Flight callout engine.  No I/O, heap, globals or clock: air data and time go
 * in, events come out, so it runs the same on a desktop and on the Teensy. */
#ifndef CALLOUT_H
#define CALLOUT_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CO_AIRSPEED_ALIVE, CO_ROTATE, CO_VY, CO_CLIMB_SLOW, CO_CHECK_FLAPS,
    CO_1000_AGL, CO_ALT_CAPTURED, CO_ALT_HIGH, CO_ALT_LOW, CO_PATTERN_FAST,
    CO_PATTERN_SLOW, CO_AOA, CO_FLAP_SPEED, CO_AIR_DATA_LOST, CO_AIR_DATA_BACK,
    CO_COUNT
} co_id_t;

/* Order among callouts only; every one ranks below any caution. */
typedef enum { CO_INFO, CO_ADVISE, CO_URGENT } co_prio_t;

typedef struct {
    const char *clip;           /* WAV base name */
    const char *phrase;
    co_prio_t prio;
    uint16_t ttl_ms;            /* discard if it could not start by then */
} co_desc_t;

typedef struct { co_id_t id; uint32_t ms; } co_event_t;

typedef enum { CO_GROUND, CO_TAKEOFF, CO_CLIMB, CO_ENROUTE, CO_PATTERN } co_phase_t;

typedef struct {
    float alive_kt, vr_kt, vy_kt;
    float climb_min_kt;         /* CO_CLIMB_SLOW below this in the initial climb */
    float vfe_kt;
    float pattern_max_kt, pattern_min_kt;
    float aoa_warn_pct;         /* 0 disables */
    float flaps_up_pct;         /* at or below this the flaps count as up */
    float pattern_ft;           /* pattern logic below this height above field */
    float hold_level_ft;        /* max spread while "level" */
    float hold_time_s;
    float hold_dev_ft;          /* speak beyond this */
    float hold_rearm_ft;        /* re-arm inside this */
    float hold_release_ft;      /* drop the captured altitude beyond this */
    float hold_depart_fpm;      /* faster than this is taken as a deliberate change */
    float repeat_s;             /* repeat interval while a condition persists */
    float lost_s;               /* silence on the link before CO_AIR_DATA_LOST */
} co_cfg_t;

typedef struct {
    bool ias_ok, alt_ok, vs_ok, aoa_ok, flaps_ok;
    float ias_kt;
    float alt_ft;               /* baro-corrected, or pressure if that is all there is */
    float baro_inhg;            /* 0 if unknown */
    float vs_fpm;
    float aoa_pct;
    float flaps_pct;
} co_input_t;

typedef struct { bool active; uint32_t since, last; uint8_t said; } co_cond_t;

#define CO_QLEN 8
typedef struct {
    co_cfg_t cfg;
    co_phase_t phase;
    bool have_field, seen_data, lost, inhibit;
    float field_ft;
    uint32_t phase_ms, last_good_ms;
    uint32_t done;              /* bit per co_id_t: said this takeoff */
    float last_ias;
    bool ias_fault;
    uint32_t last_frame_ms;
    bool climbed;
    bool been_level_low;
    uint32_t slow_gnd_ms;
    bool slow_gnd;
    /* altitude hold */
    bool win_ok, held;
    float win_lo, win_hi, target_ft, baro;
    uint32_t win_ms, grace_until;
    bool grace;
    co_cond_t c_climb, c_dev, c_fast, c_slow, c_aoa, c_flap;
    co_event_t q[CO_QLEN];
    uint8_t qh, qn;
} co_t;

void co_defaults(co_cfg_t *cfg);
/* Set one field by name, for a config file on disk or SD.  False if unknown. */
bool co_cfg_set(co_cfg_t *cfg, const char *key, float value);
/* NULL if usable, else what is wrong. */
const char *co_cfg_check(const co_cfg_t *cfg);

void co_init(co_t *c, const co_cfg_t *cfg);
void co_update(co_t *c, const co_input_t *in, uint32_t now_ms);  /* each frame */
void co_tick(co_t *c, uint32_t now_ms);                          /* every loop */
bool co_next(co_t *c, co_event_t *ev);
void co_set_inhibit(co_t *c, bool on);
/* Destination elevation when known; otherwise the departure field is used. */
void co_set_field(co_t *c, float elev_ft);
const co_desc_t *co_desc(co_id_t id);
const char *co_phase_name(co_phase_t p);

#ifdef __cplusplus
}
#endif
#endif
