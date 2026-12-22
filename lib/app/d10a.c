#include "d10a.h"
#include <string.h>

void d10a_init(d10a_rx_t *rx) { memset(rx, 0, sizeof *rx); }

static bool dec(const char *p, int w, float *v)
{
    int32_t n = 0;
    int i = p[0] == '+' || p[0] == '-';
    for (int k = i; k < w; k++) {
        if (p[k] < '0' || p[k] > '9') return false;
        n = n * 10 + (p[k] - '0');
    }
    *v = (float)(p[0] == '-' ? -n : n);
    return true;
}

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

bool d10a_feed(d10a_rx_t *rx, uint8_t c, g3x_air_t *o)
{
    if (rx->len < D10A_LEN) rx->buf[rx->len] = (char)c;
    if (rx->len <= D10A_LEN) rx->len++;
    if (c != '\n') return false;

    const char *b = rx->buf;
    uint8_t n = rx->len, s = 0;
    rx->len = 0;
    if (n != D10A_LEN || b[51] != '\r') { rx->bad++; rx->disp_ok = false; return false; }
    for (int i = 0; i < 49; i++) s = (uint8_t)(s + (uint8_t)b[i]);
    int h = hexval(b[49]), l = hexval(b[50]), st = hexval(b[46]);
    if (h < 0 || l < 0 || st < 0 || s != (uint8_t)(h << 4 | l)) {
        rx->bad++;
        rx->disp_ok = false;
        return false;
    }
    rx->good++;
    float v;
    if (!(st & 1)) {
        rx->displayed++;
        if ((rx->disp_ok = dec(b + 24, 5, &v))) rx->disp_ft = v * 3.28084f;
        return false;
    }
    memset(o, 0, sizeof *o);
    if ((o->ias_ok  = dec(b + 20, 4, &v))) o->ias_kt = v * 0.194384f;   /* 0.1 m/s */
    if ((o->palt_ok = dec(b + 24, 5, &v))) o->palt_ft = v * 3.28084f;   /* m */
    if ((o->vs_ok   = dec(b + 29, 4, &v))) o->vs_fpm = v * 6.0f;        /* 0.1 ft/s */
    if ((o->nz_ok   = dec(b + 36, 3, &v))) o->nz_g = v * -0.1f;       /* -0.9 at rest */
    if ((o->aoa_ok  = dec(b + 39, 2, &v))) o->aoa_pct = v;
    if (o->palt_ok && rx->disp_ok) {
        o->baro_ok = true;
        o->baro_inhg = g3x_setting_inhg(o->palt_ft, rx->disp_ft);
    }
    rx->disp_ok = false;
    return true;
}
