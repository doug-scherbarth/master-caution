#include "callout.h"
#include <stddef.h>
#include <string.h>

static const co_desc_t DESC[CO_COUNT] = {
    [CO_AIRSPEED_ALIVE] = { "ALIVE",    "airspeed alive",     CO_INFO,   1500 },
    [CO_ROTATE]         = { "ROTATE",   "rotate",             CO_ADVISE, 1000 },
    [CO_VY]             = { "VY",       "V Y",                CO_INFO,   2000 },
    [CO_CLIMB_SLOW]     = { "CLMBSLOW", "airspeed, airspeed", CO_URGENT, 1500 },
    [CO_CHECK_FLAPS]    = { "FLAPS",    "check flaps",        CO_ADVISE, 5000 },
    [CO_1000_AGL]       = { "1000AGL",  "one thousand, pump and power", CO_INFO, 5000 },
    [CO_ALT_CAPTURED]   = { "ALTCAP",   "altitude captured",  CO_INFO,   5000 },
    [CO_ALT_HIGH]       = { "ALTHIGH",  "altitude, high",     CO_ADVISE, 3000 },
    [CO_ALT_LOW]        = { "ALTLOW",   "altitude, low",      CO_ADVISE, 3000 },
    [CO_PATTERN_FAST]   = { "FAST",     "fast",               CO_ADVISE, 1500 },
    [CO_PATTERN_SLOW]   = { "SLOW",     "slow, slow",         CO_URGENT, 1500 },
    [CO_AOA]            = { "AOA",      "angle, angle",       CO_URGENT, 1000 },
    [CO_FLAP_SPEED]     = { "FLAPSPD",  "flap speed",         CO_URGENT, 1500 },
    [CO_AIR_DATA_LOST]  = { "ADLOST",   "air data offline", CO_ADVISE, 10000 },
    [CO_AIR_DATA_BACK]  = { "ADBACK",   "air data online",    CO_INFO,   5000 },
};

const co_desc_t *co_desc(co_id_t id)
{
    return (unsigned)id < CO_COUNT ? &DESC[id] : NULL;
}

const char *co_phase_name(co_phase_t p)
{
    static const char *const n[] = { "ground", "takeoff", "climb", "enroute", "pattern" };
    return (unsigned)p < 5 ? n[p] : "?";
}

/* Speeds are typical RV-7A starting values, KIAS, NOT verified for this airplane.
 * CALLOUTS.CFG gives the source of each one. */
void co_defaults(co_cfg_t *c)
{
    *c = (co_cfg_t){
        .alive_kt = 30, .vr_kt = 55, .vy_kt = 95, .climb_min_kt = 68,
        .vfe_kt = 87, .pattern_max_kt = 100, .pattern_min_kt = 65,
        .aoa_warn_pct = 0, .flaps_up_pct = 5, .pattern_ft = 1300,
        .hold_level_ft = 60, .hold_time_s = 30,
        .hold_dev_ft = 120, .hold_rearm_ft = 60, .hold_release_ft = 400,
        .hold_depart_fpm = 400, .repeat_s = 15, .lost_s = 3,
    };
}

#define K(f) { #f, offsetof(co_cfg_t, f) }
static const struct { const char *name; size_t off; } KEYS[] = {
    K(alive_kt), K(vr_kt), K(vy_kt), K(climb_min_kt), K(vfe_kt), K(pattern_max_kt),
    K(pattern_min_kt), K(aoa_warn_pct), K(flaps_up_pct), K(pattern_ft),
    K(hold_level_ft), K(hold_time_s), K(hold_dev_ft),
    K(hold_rearm_ft), K(hold_release_ft), K(hold_depart_fpm), K(repeat_s), K(lost_s),
};
#undef K

bool co_cfg_set(co_cfg_t *c, const char *key, float v)
{
    for (size_t i = 0; i < sizeof KEYS / sizeof KEYS[0]; i++)
        if (!strcmp(KEYS[i].name, key)) {
            memcpy((char *)c + KEYS[i].off, &v, sizeof v);
            return true;
        }
    return false;
}

const char *co_cfg_check(const co_cfg_t *c)
{
    /* Written so that a NaN fails. */
    if (!(c->alive_kt > 0 && c->alive_kt < c->vr_kt)) return "need 0 < alive_kt < vr_kt";
    if (!(c->vr_kt < c->climb_min_kt && c->climb_min_kt < c->vy_kt))
        return "need vr_kt < climb_min_kt < vy_kt";
    if (!(c->pattern_min_kt > 0 && c->pattern_min_kt < c->pattern_max_kt))
        return "need 0 < pattern_min_kt < pattern_max_kt";
    if (!(c->vfe_kt > c->pattern_min_kt)) return "need vfe_kt > pattern_min_kt";
    if (!(c->hold_rearm_ft > 0 && c->hold_rearm_ft < c->hold_dev_ft &&
          c->hold_dev_ft < c->hold_release_ft))
        return "need 0 < hold_rearm_ft < hold_dev_ft < hold_release_ft";
    if (!(c->hold_time_s > 0 && c->repeat_s > 0 && c->lost_s > 0)) return "times must be > 0";
    return NULL;
}

void co_init(co_t *c, const co_cfg_t *cfg)
{
    memset(c, 0, sizeof *c);
    c->cfg = *cfg;
}

void co_set_inhibit(co_t *c, bool on)
{
    c->inhibit = on;
    if (on) c->qn = 0;
}

void co_set_field(co_t *c, float ft) { c->field_ft = ft; c->have_field = true; }

bool co_next(co_t *c, co_event_t *ev)
{
    if (!c->qn) return false;
    *ev = c->q[c->qh];
    c->qh = (uint8_t)((c->qh + 1) % CO_QLEN);
    c->qn--;
    return true;
}

static void say(co_t *c, co_id_t id, uint32_t now)
{
    if (c->inhibit) return;
    if (c->qn == CO_QLEN) {                 /* full: lose the oldest, not the newest */
        c->qh = (uint8_t)((c->qh + 1) % CO_QLEN);
        c->qn--;
    }
    c->q[(c->qh + c->qn++) % CO_QLEN] = (co_event_t){ id, now };
}

static void once(co_t *c, co_id_t id, uint32_t now)
{
    if (c->done & (1u << id)) return;
    c->done |= 1u << id;
    say(c, id, now);
}

static uint32_t ms(float s) { return (uint32_t)(s * 1000.0f); }

/* Debounced condition.  Speaks once `on` has lasted hold_ms, then every
 * repeat_ms, at most max_say times.  Re-arms only when `clear` is true, which
 * callers set some way back from the trip point. */
static bool cond(co_cond_t *k, bool on, bool clear, uint32_t now,
                 uint32_t hold_ms, uint32_t repeat_ms, uint8_t max_say)
{
    if (clear) { memset(k, 0, sizeof *k); return false; }
    if (!on) { if (!k->said) k->active = false; return false; }
    if (!k->active) { k->active = true; k->since = now; }
    if (k->said >= max_say) return false;
    if (k->said ? now - k->last < repeat_ms : now - k->since < hold_ms) return false;
    k->said++;
    k->last = now;
    return true;
}

static void enter(co_t *c, co_phase_t p, uint32_t now)
{
    if (p == c->phase) return;
    c->phase = p;
    c->phase_ms = now;
    c->been_level_low = c->slow_gnd = false;
    memset(&c->c_climb, 0, sizeof c->c_climb);
    memset(&c->c_fast, 0, sizeof c->c_fast);
    memset(&c->c_slow, 0, sizeof c->c_slow);
    if (p == CO_GROUND) { c->done = 0; c->climbed = false; }
}

static bool airborne(const co_t *c) { return c->phase >= CO_CLIMB; }

/* The V-Speed ADS feed reads down to 0.  Other sources blank a low IAS, so blank
 * after slow still means slow, and blank after fast is a fault. */
static bool rolling_slow(const co_t *c, const co_input_t *in)
{
    return in->ias_ok ? in->ias_kt < c->cfg.alive_kt : c->last_ias < c->cfg.alive_kt + 10;
}

static void phase_step(co_t *c, const co_input_t *in, float agl, uint32_t now)
{
    const co_cfg_t *g = &c->cfg;
    float ias = in->ias_ok ? in->ias_kt : 0;

    switch (c->phase) {
    case CO_GROUND:
        /* Track the field, and any baro change, until the takeoff roll. */
        if (in->alt_ok && ias < g->alive_kt) {
            c->field_ft = in->alt_ft;
            c->have_field = true;
        }
        if (ias >= g->alive_kt) {
            /* First speed seen is already above Vr: we were switched on in flight,
             * and the "field" just recorded is only our present altitude. */
            bool flying = ias > g->vr_kt;
            if (flying) c->have_field = false;
            enter(c, flying ? CO_ENROUTE : CO_TAKEOFF, now);
        }
        break;
    case CO_TAKEOFF:
        if (rolling_slow(c, in) && !(in->ias_ok && ias > g->alive_kt - 5))
            enter(c, CO_GROUND, now);
        else if (in->alt_ok && agl > 50 && ias > g->vr_kt) enter(c, CO_CLIMB, now);
        break;
    case CO_CLIMB:
        if (agl > g->pattern_ft + 100) enter(c, CO_ENROUTE, now);
        /* Level at pattern altitude for a closed circuit. */
        else if (in->vs_ok && agl > 500 && in->vs_fpm < 100) {
            if (!c->been_level_low) { c->been_level_low = true; c->phase_ms = now; }
            if (now - c->phase_ms > 15000) enter(c, CO_PATTERN, now);
        } else c->been_level_low = false;
        break;
    case CO_ENROUTE:
        if (c->have_field && in->alt_ok && agl < g->pattern_ft && in->vs_ok &&
            in->vs_fpm < 100 && in->ias_ok && ias < g->pattern_max_kt + 25)
            enter(c, CO_PATTERN, now);
        else if (in->flaps_ok && in->flaps_pct > g->flaps_up_pct)
            enter(c, CO_PATTERN, now);      /* away from the departure field */
        break;
    case CO_PATTERN:
        if (in->vs_ok && in->vs_fpm > 400 && in->ias_ok && ias > g->climb_min_kt &&
            !(in->flaps_ok && in->flaps_pct > g->flaps_up_pct) && agl > 200)
            enter(c, agl > g->pattern_ft ? CO_ENROUTE : CO_CLIMB, now);
        else if (in->ias_ok && ias > g->pattern_max_kt + 40)
            enter(c, CO_ENROUTE, now);      /* low cruise, not a circuit */
        break;
    }

    /* Landed.  Needs time, so a dropout or a slow-flight wobble cannot fake it. */
    if (airborne(c)) {
        if (rolling_slow(c, in)) {
            if (!c->slow_gnd) { c->slow_gnd = true; c->slow_gnd_ms = now; }
            if (now - c->slow_gnd_ms > 3000) enter(c, CO_GROUND, now);
        } else c->slow_gnd = false;
    }
}

static void takeoff_rules(co_t *c, const co_input_t *in, float agl, uint32_t now)
{
    const co_cfg_t *g = &c->cfg;
    bool roll = c->phase == CO_TAKEOFF, climb = c->phase == CO_CLIMB;
    if (!roll && !climb) return;

    if (in->ias_ok) {
        if (roll && in->ias_kt >= g->alive_kt) once(c, CO_AIRSPEED_ALIVE, now);
        if (roll && in->ias_kt >= g->vr_kt) once(c, CO_ROTATE, now);
        if (climb && in->ias_kt >= g->vy_kt) once(c, CO_VY, now);
        if (in->ias_kt >= g->climb_min_kt) c->climbed = true;
        if (climb && c->climbed &&
            cond(&c->c_climb, in->ias_kt < g->climb_min_kt,
                 in->ias_kt > g->climb_min_kt + 4, now, 700, 4000, 5))
            say(c, CO_CLIMB_SLOW, now);
    }
    if (climb && in->alt_ok) {
        if (agl > 400 && in->flaps_ok && in->flaps_pct > g->flaps_up_pct)
            once(c, CO_CHECK_FLAPS, now);
        if (agl > 1000) once(c, CO_1000_AGL, now);
    }
}

static void hold_rules(co_t *c, const co_input_t *in, uint32_t now)
{
    const co_cfg_t *g = &c->cfg;
    if (c->phase != CO_ENROUTE) { c->held = c->win_ok = false; return; }
    if (!in->alt_ok) { c->win_ok = false; return; }

    /* A new altimeter setting moves indicated altitude with no change of flight
     * path.  Give the pilot time to fly back to the same indicated altitude. */
    /* The threshold rides over rounding when the setting is a derived value. */
    float db = in->baro_inhg - c->baro;
    if (in->baro_inhg != 0 && (c->baro == 0 || db > 0.025f || db < -0.025f)) {
        if (c->baro != 0) {
            c->grace = true;
            c->grace_until = now + 45000u;
            c->win_ok = false;
        }
        c->baro = in->baro_inhg;
    }
    if (c->grace && (int32_t)(now - c->grace_until) >= 0) c->grace = false;

    float alt = in->alt_ft;
    if (c->held) {
        float dev = alt - c->target_ft, mag = dev < 0 ? -dev : dev;
        if (mag > g->hold_release_ft) { c->held = c->win_ok = false; return; }
        if (c->grace) return;
        float vs = in->vs_ok ? (in->vs_fpm < 0 ? -in->vs_fpm : in->vs_fpm) : 0;
        uint8_t max = vs > g->hold_depart_fpm ? 1 : 3;
        if (cond(&c->c_dev, mag > g->hold_dev_ft, mag < g->hold_rearm_ft, now,
                 1000, ms(g->repeat_s), max))
            say(c, dev > 0 ? CO_ALT_HIGH : CO_ALT_LOW, now);
        /* Settled somewhere new, inside the release band: fall through to re-capture. */
        if (mag <= g->hold_dev_ft) { c->win_ok = false; return; }
    }

    if (!c->win_ok) {
        c->win_ok = true;
        c->win_ms = now;
        c->win_lo = c->win_hi = alt;
        return;
    }
    if (alt < c->win_lo) c->win_lo = alt;
    if (alt > c->win_hi) c->win_hi = alt;
    if (c->win_hi - c->win_lo > g->hold_level_ft) { c->win_ok = false; return; }
    /* Once holding, take longer to accept a new level than to warn about it. */
    uint32_t need = ms(g->hold_time_s) + (c->held ? 3 * ms(g->repeat_s) : 0);
    if (now - c->win_ms < need) return;

    float mid = 0.5f * (c->win_lo + c->win_hi);
    float hund = 100.0f * (float)(int32_t)(mid / 100.0f + (mid < 0 ? -0.5f : 0.5f));
    float off = mid - hund;
    c->target_ft = (off < 40 && off > -40) ? hund : mid;
    c->held = true;
    c->win_ok = false;
    memset(&c->c_dev, 0, sizeof c->c_dev);
    say(c, CO_ALT_CAPTURED, now);
}

static void speed_rules(co_t *c, const co_input_t *in, float agl, uint32_t now)
{
    const co_cfg_t *g = &c->cfg;
    if (!airborne(c)) {
        memset(&c->c_aoa, 0, sizeof c->c_aoa);
        memset(&c->c_flap, 0, sizeof c->c_flap);
        return;
    }
    /* Near a known runway the flare is supposed to be slow. */
    bool flare = c->have_field && in->alt_ok && agl < 60 && agl > -200;
    bool aoa_said = false;

    if (in->aoa_ok && g->aoa_warn_pct > 0 && !flare)
        aoa_said = cond(&c->c_aoa, in->aoa_pct >= g->aoa_warn_pct,
                        in->aoa_pct < g->aoa_warn_pct - 8, now, 300, 3000, 10);
    if (aoa_said) say(c, CO_AOA, now);

    if (!in->ias_ok) return;
    if (in->flaps_ok &&
        cond(&c->c_flap, in->flaps_pct > g->flaps_up_pct && in->ias_kt > g->vfe_kt,
             in->flaps_pct <= g->flaps_up_pct || in->ias_kt < g->vfe_kt - 3,
             now, 500, 5000, 4))
        say(c, CO_FLAP_SPEED, now);

    if (c->phase != CO_PATTERN) return;
    if (cond(&c->c_fast, in->ias_kt > g->pattern_max_kt,
             in->ias_kt < g->pattern_max_kt - 5, now, 5000, ms(g->repeat_s), 2))
        say(c, CO_PATTERN_FAST, now);
    if (!flare && !aoa_said &&
        cond(&c->c_slow, in->ias_kt < g->pattern_min_kt,
             in->ias_kt > g->pattern_min_kt + 3, now, 700, 4000, 3))
        say(c, CO_PATTERN_SLOW, now);
}

void co_tick(co_t *c, uint32_t now)
{
    if (c->seen_data && !c->lost && now - c->last_good_ms >= ms(c->cfg.lost_s)) {
        c->lost = true;
        c->win_ok = false;
        say(c, CO_AIR_DATA_LOST, now);
    }
}

void co_update(co_t *c, const co_input_t *raw, uint32_t now)
{
    /* V-Speed ADS has no "invalid" marking, so a failed airspeed may arrive as 0.
     * No aeroplane goes from flying speed to nothing between two frames. */
    co_input_t fixed = *raw;
    const co_input_t *in = &fixed;
    if (raw->ias_ok) {
        if (raw->ias_kt >= c->cfg.alive_kt) c->ias_fault = false;
        else if (c->last_ias > c->cfg.alive_kt + 10 && c->last_ias - raw->ias_kt > 20 &&
                 now - c->last_frame_ms < 1000)
            c->ias_fault = true;
        if (c->ias_fault) fixed.ias_ok = false;
    }
    c->last_frame_ms = now;

    bool usable = in->alt_ok && (in->ias_ok || rolling_slow(c, in));
    if (usable) {
        c->last_good_ms = now;
        c->seen_data = true;
        if (c->lost) { c->lost = false; say(c, CO_AIR_DATA_BACK, now); }
    }
    co_tick(c, now);

    float agl = in->alt_ok && c->have_field ? in->alt_ft - c->field_ft : 0;
    phase_step(c, in, agl, now);
    if (in->alt_ok && c->have_field) agl = in->alt_ft - c->field_ft;
    takeoff_rules(c, in, agl, now);
    hold_rules(c, in, now);
    speed_rules(c, in, agl, now);

    if (in->ias_ok) c->last_ias = in->ias_kt;
}
