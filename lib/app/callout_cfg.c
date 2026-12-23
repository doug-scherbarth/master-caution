// lib/app/callout_cfg.c
#include "callout_cfg.h"
#include "ini_util.h"
#include "hal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FILE_MAX 4096u

static bool parse_bool(const char *s, bool *out) {
    if (!strcmp(s, "yes") || !strcmp(s, "true")  || !strcmp(s, "1")) { *out = true;  return true; }
    if (!strcmp(s, "no")  || !strcmp(s, "false") || !strcmp(s, "0")) { *out = false; return true; }
    return false;
}

static bool parse_num(const char *s, float *out) {
    char *end;
    *out = strtof(s, &end);
    return end != s && *end == '\0' && isfinite(*out);
}

// Copy s[0..n) without surrounding blanks, lower-cased.
static void copy_trim(char *dst, size_t cap, const char *s, size_t n) {
    while (n && (*s == ' ' || *s == '\t')) { s++; n--; }
    while (n && (s[n-1] == ' ' || s[n-1] == '\t')) n--;
    if (n >= cap) n = cap - 1;
    memcpy(dst, s, n);
    dst[n] = '\0';
    ini_str_lower(dst);
}

void callout_cfg_parse(const char *text, callout_cfg_t *out) {
    memset(out, 0, sizeof(*out));
    co_defaults(&out->co);
    out->vfe_kt      = out->co.vfe_kt;
    out->link_wait_s = LINK_WAIT_S_DEFAULT;
    if (!text) { out->why = "no /CALLOUTS.CFG"; return; }

    bool        want = false;
    const char *bad  = NULL;
    char        line[128];
    while (ini_next_line(&text, line, sizeof(line)) || *text) {
        const char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0' || *p == ';' || *p == '#' || *p == '[') continue;

        const char *eq = strchr(p, '=');
        if (!eq) { bad = "line without '='"; continue; }
        char key[32], val[32];
        char raw[128];
        strcpy(raw, eq + 1);                 // shorter than line[]
        ini_strip_comment(raw);
        copy_trim(key, sizeof(key), p, (size_t)(eq - p));
        copy_trim(val, sizeof(val), raw, strlen(raw));

        float v;
        if (!strcmp(key, "enabled")) {
            if (!parse_bool(val, &want)) bad = "bad enabled value";
        } else if (!strcmp(key, "flap_line_wired")) {
            if (!parse_bool(val, &out->flap_line_wired)) bad = "bad flap_line_wired value";
        } else if (!parse_num(val, &v)) {
            bad = "value is not a number";
        } else if (!strcmp(key, "link_wait_s")) {
            if (v >= LINK_WAIT_S_MIN && v <= LINK_WAIT_S_MAX) out->link_wait_s = v;
            else bad = "link_wait_s out of range";
        } else if (!strcmp(key, "vfe_kt") && !(v >= VFE_MIN_KT && v <= VFE_MAX_KT)) {
            bad = "vfe_kt out of range";
        } else if (!strcmp(key, "aoa_warn_pct") && v != 0.0f) {
            bad = "aoa_warn_pct must stay 0: AOA is not calibrated";
        } else if (!co_cfg_set(&out->co, key, v)) {
            bad = "unknown key";
        } else if (!strcmp(key, "vfe_kt")) {
            out->vfe_kt        = v;
            out->vfe_from_file = true;
        }
    }
    if (!bad) bad = co_cfg_check(&out->co);
    out->why     = bad ? bad : (want ? NULL : "enabled = no");
    out->enabled = out->why == NULL;
}

void callout_cfg_load(callout_cfg_t *out) {
    static char s_buf[FILE_MAX];
    size_t len = 0;
    hal_sd_status_t st = hal_sd_read_file("/CALLOUTS.CFG", s_buf, sizeof(s_buf), &len);
    callout_cfg_parse(st == HAL_SD_OK ? s_buf : NULL, out);
    if (st == HAL_SD_TOO_BIG || st == HAL_SD_IO_ERROR) out->why = "/CALLOUTS.CFG unreadable";
}
