#include "modem_rx_int.h"
#include "modem_fec.h"
#include "tc.h"
#include "arena.h"

#define NBMAX MRX_NBMAX
#define R2 0.70710678f

static const mrx_prof profs[2] = {
    { 256, 24, 280, 8, 104, 12, 26 },
    { 1024, 1536, 2560, 30, 204, 1472, 51 },
};

const mrx_prof *mrx_profile(int pid) { return &profs[pid & 1]; }
int32_t mrx_seg_samples(int pid, int ng) { return TC_CHIRP_N + (int32_t)profs[pid & 1].sym * (2 + 7 * ng); }

typedef mrx_cvec cvec;
#define xre (tc_mem.rx.xre)
#define xim (tc_mem.rx.xim)

static uint8_t train_d[NBMAX];
static float inv_gain;

static void setup(const mrx_prof *p) {
    tc_dsp_init();
    tc_pcg g;
    tc_pcg_seed(&g, 0x7261, 56);
    for (int u = 0; u < p->nb; u++) train_d[u] = (uint8_t)(tc_pcg_next(&g) & 3);
    inv_gain = tc_dsp_sqrt(2.f * (float)p->nb) / (float)p->n;
}

static void symbol(const mrx_prof *p, const int16_t *buf, int32_t start, cvec *y) {
    const int16_t *s = buf + start + p->win;
    for (int i = 0; i < p->n; i++) { xre[i] = (float)s[i] * (1.f / 32768); xim[i] = 0.f; }
    tc_fft(xre, xim, p->n);
    for (int u = 0; u < p->nb; u++) { y->re[u] = xre[p->k0 + u] * inv_gain; y->im[u] = xim[p->k0 + u] * inv_gain; }
}

static void train_h(const mrx_prof *p, const int16_t *buf, int32_t start, cvec *h) {
    symbol(p, buf, start, h);
    for (int u = 0; u < p->nb; u++) {
        float xr = (train_d[u] & 1) ? -R2 : R2, xi = (train_d[u] & 2) ? -R2 : R2, r = h->re[u], i = h->im[u];
        h->re[u] = r * xr + i * xi;
        h->im[u] = i * xr - r * xi;
    }
}

int mrx_header(int pid, const int16_t *buf, int len, int32_t pos, tc_seg_hdr *h) {
    const mrx_prof *p = &profs[pid & 1];
    int32_t t0 = pos + TC_CHIRP_N;
    if (len < t0 + 2 * p->sym) return -1;
    cvec *h0 = &tc_mem.rx.h0, *y = &tc_mem.rx.y;
    setup(p);
    train_h(p, buf, t0, h0);
    symbol(p, buf, t0 + p->sym, y);
    float acc[24] = {0};
    for (int u = 0; u < p->nb; u++) {
        float m = h0->re[u] * h0->re[u] + h0->im[u] * h0->im[u];
        acc[u % 24] += (y->re[u] * h0->re[u] + y->im[u] * h0->im[u]) / (m > 1e-9f ? m : 1e-9f);
    }
    uint8_t w[3] = {0, 0, 0};
    for (int i = 0; i < 24; i++) if (acc[i] < 0.f) w[i >> 3] |= (uint8_t)(0x80 >> (i & 7));
    return (tc_seg_hdr_parse(w, h) < 0 || h->profile != pid) ? 1 : 0;
}

static float energy(const cvec *h, int nb) {
    float e = 0.f;
    for (int u = 0; u < nb; u++) e += h->re[u] * h->re[u] + h->im[u] * h->im[u];
    return e;
}

/* Fits theta[k] = a + b k to the phase of hb / ha over the bins. The phase rate per symbol is rate = theta / 7. */
static void rates(const cvec *ha, const cvec *hb, int nb, float *rate) {
    cvec *d = &tc_mem.rx.d;
    float sr = 0.f, si = 0.f, ar = 0.f, ai = 0.f;
    for (int u = 0; u < nb; u++) {
        d->re[u] = hb->re[u] * ha->re[u] + hb->im[u] * ha->im[u];
        d->im[u] = hb->im[u] * ha->re[u] - hb->re[u] * ha->im[u];
    }
    for (int u = 0; u + 1 < nb; u++) {
        sr += d->re[u + 1] * d->re[u] + d->im[u + 1] * d->im[u];
        si += d->im[u + 1] * d->re[u] - d->re[u + 1] * d->im[u];
    }
    float b = tc_dsp_atan2(si, sr);
    for (int u = 0; u < nb; u++) {
        float s, c;
        tc_dsp_sincos(-b * (float)u * (1.f / 6.28318531f), &s, &c);
        ar += d->re[u] * c - d->im[u] * s;
        ai += d->re[u] * s + d->im[u] * c;
    }
    float a = tc_dsp_atan2(ai, ar);
    for (int u = 0; u < nb; u++) rate[u] = (a + b * (float)u) * (1.f / 7);
}

static uint8_t quant(float v) {                 /* Monotonic log scale with 8 levels per octave. Inputs from 2^-20 to 2^7 map to 0 to 216. */
    union { float f; uint32_t u; } b = { v };
    int32_t q = (int32_t)(b.u >> 20) - (int32_t)((127 - 20) << 3);
    return q < 0 ? 0 : q > 255 ? 255 : (uint8_t)q;
}

static void bin(const float yr[6], const float yi[6], float har, float hai, float hbr, float hbi, int use_b, float rt,
                uint8_t d[6], uint8_t rel[6]) {
    float er[8], ei[8], cr, ci;
    tc_dsp_sincos(rt * (1.f / 6.28318531f), &ci, &cr);
    er[0] = 1.f; ei[0] = 0.f;
    for (int m = 1; m < 8; m++) { er[m] = er[m - 1] * cr - ei[m - 1] * ci; ei[m] = er[m - 1] * ci + ei[m - 1] * cr; }
    float sr = har, si = hai;
    int cnt = 1;
    for (int m = 1; m <= 6; m++) {
        float hr = har * er[m] - hai * ei[m], hi = har * ei[m] + hai * er[m];
        if (use_b) {
            float k = (float)m * (1.f / 7), br = hbr * er[7 - m] + hbi * ei[7 - m], bi = hbi * er[7 - m] - hbr * ei[7 - m];
            hr = (1.f - k) * hr + k * br; hi = (1.f - k) * hi + k * bi;
        }
        float zr = yr[m - 1] * hr + yi[m - 1] * hi, zi = yi[m - 1] * hr - yr[m - 1] * hi;
        float xr = zr < 0.f ? -R2 : R2, xi = zi < 0.f ? -R2 : R2;
        float qr = yr[m - 1] * xr + yi[m - 1] * xi, qi = yi[m - 1] * xr - yr[m - 1] * xi;
        sr += qr * er[m] + qi * ei[m]; si += qi * er[m] - qr * ei[m];
        cnt++;
    }
    if (use_b) { sr += hbr * er[7] + hbi * ei[7]; si += hbi * er[7] - hbr * ei[7]; cnt++; }
    sr /= (float)cnt; si /= (float)cnt;
    for (int m = 1; m <= 6; m++) {
        float hr = sr * er[m] - si * ei[m], hi = sr * ei[m] + si * er[m];
        float zr = yr[m - 1] * hr + yi[m - 1] * hi, zi = yi[m - 1] * hr - yr[m - 1] * hi;
        float az = zr < 0.f ? -zr : zr, bz = zi < 0.f ? -zi : zi, mag = tc_dsp_sqrt(hr * hr + hi * hi);
        d[m - 1] = (uint8_t)((zr < 0.f) | ((zi < 0.f) << 1));
        rel[m - 1] = quant((az < bz ? az : bz) / (mag > 1e-9f ? mag : 1e-9f));
    }
}

void mrx_demod(int pid, const int16_t *buf, int32_t pos, int ng, uint8_t *raw, uint8_t *rel) {
    const mrx_prof *p = &profs[pid & 1];
    cvec *ha = &tc_mem.rx.ha, *hb = &tc_mem.rx.hb, *ys = tc_mem.rx.ys;
    float *rate = tc_mem.rx.rate;
    uint8_t gs[6 * 51], gr[6 * 51], go[6 * 51], d[6], r[6];
    int gbytes = 6 * p->bsym;
    int32_t t = pos + TC_CHIRP_N;
    setup(p);
    memset(rate, 0, sizeof tc_mem.rx.rate);
    train_h(p, buf, t + p->sym * 2, ha);
    for (int g = 0; g < ng; g++) {
        int32_t base = t + p->sym * (2 + 7 * g);
        int use_b = 0;
        if (g + 1 < ng) {
            train_h(p, buf, base + p->sym * 7, hb);
            float ea = energy(ha, p->nb), eb = energy(hb, p->nb);
            use_b = eb > 0.05f * ea && ea > 0.05f * eb;
            if (use_b) rates(ha, hb, p->nb, rate);
        }
        for (int m = 0; m < 6; m++) symbol(p, buf, base + p->sym * (m + 1), &ys[m]);
        memset(gs, 0, sizeof gs);
        memset(gr, 255, sizeof gr);
        for (int u = 0; u < p->nb; u++) {
            float yr[6], yi[6];
            for (int m = 0; m < 6; m++) { yr[m] = ys[m].re[u]; yi[m] = ys[m].im[u]; }
            bin(yr, yi, ha->re[u], ha->im[u], hb->re[u], hb->im[u], use_b, rate[u], d, r);
            int q = u / p->bsym, at = u % p->bsym;
            for (int m = 0; m < 6; m++) {
                gs[m * p->bsym + at] |= (uint8_t)(d[m] << (6 - 2 * q));
                if (r[m] < gr[m * p->bsym + at]) gr[m * p->bsym + at] = r[m];
            }
        }
        tc_grp_deinterleave(gs, go, p->bsym);
        tc_grp_dewhiten(go, gbytes, g);
        memcpy(raw + g * gbytes, go, (size_t)gbytes);
        tc_grp_deinterleave(gr, go, p->bsym);
        memcpy(rel + g * gbytes, go, (size_t)gbytes);
        *ha = *hb;
    }
}
