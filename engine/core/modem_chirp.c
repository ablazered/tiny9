/* Chirp search by overlap-save FFT correlation. Profiles F and A share one complex FFT (F real, A imaginary). */
#include "modem_rx_int.h"
#include "modem_fec.h"
#include "arena.h"

#define N TC_FFT_MAX
#define BLOCK (N - TC_CHIRP_N + 1 - 1)
#define MAXC 24

#define xre (tc_mem.rx.xre)
#define xim (tc_mem.rx.xim)
#define tre (tc_mem.rx.tre)
#define tim (tc_mem.rx.tim)
static float tpl_energy[2];
static uint8_t tpl_ready;

void mrx_chirp_forget(void) { tpl_ready = 0; }

typedef struct { int32_t s, bj, skip; float best; uint8_t act; } finder;
typedef struct { int32_t pos; float v; uint8_t pid; } cand;

static void make_templates(void) {
    for (int p = 0; p < 2; p++) {
        float *dst = p ? tim : tre, e = 0.f;
        tc_chirp(p ? 1 : 0, dst);
        for (int i = 0; i < TC_CHIRP_N; i++) e += dst[i] * dst[i];
        tpl_energy[p] = e;
        for (int i = TC_CHIRP_N; i < N; i++) dst[i] = 0.f;
    }
    tc_fft(tre, tim, N);
    tpl_ready = 1;
}

static void emit(finder *f, int pid, cand *cs, int *nc) {
    if (*nc < MAXC) { cs[*nc].pos = f->bj; cs[*nc].v = f->best; cs[*nc].pid = (uint8_t)pid; (*nc)++; }
    f->act = 0;
    f->skip = f->bj + TC_CHIRP_N;
}

static void step(finder *f, int pid, int32_t i, float v, cand *cs, int *nc) {
    if (f->act && i >= f->s + TC_CHIRP_N / 2) emit(f, pid, cs, nc);
    if (i < f->skip) return;
    if (!f->act) { if (v > 0.2f) { f->act = 1; f->s = i; f->best = v; f->bj = i; } }
    else if (v > f->best) { f->best = v; f->bj = i; }
}

static int first_merged(cand *cs, int nc, cand *out) {
    if (!nc) return 0;
    for (int i = 1; i < nc; i++)
        for (int j = i; j > 0 && cs[j].pos < cs[j - 1].pos; j--) { cand t = cs[j]; cs[j] = cs[j - 1]; cs[j - 1] = t; }
    *out = cs[0];
    for (int i = 1; i < nc; i++) {
        int32_t d = cs[i].pos - out->pos;
        if (d >= TC_CHIRP_N / 2) break;
        if (cs[i].v > out->v) *out = cs[i];
    }
    return 1;
}

static void block(const int16_t *buf, int len, int32_t b0, int32_t count, finder *fi, cand *cs, int *nc) {
    for (int i = 0; i < N; i++) {
        xre[i] = b0 + i < len ? (float)buf[b0 + i] * (1.f / 32768) : 0.f;
        xim[i] = 0.f;
    }
    tc_fft(xre, xim, N);
    for (int k = 0; k < N; k++) {
        int m = (N - k) & (N - 1);
        float tfr = 0.5f * (tre[k] + tre[m]), tfi = 0.5f * (tim[k] - tim[m]);
        float tar = 0.5f * (tim[k] + tim[m]), tai = -0.5f * (tre[k] - tre[m]);
        float xr = xre[k], xi = xim[k];
        float fr = xr * tfr + xi * tfi, fi_ = xi * tfr - xr * tfi;
        float ar = xr * tar + xi * tai, ai = xi * tar - xr * tai;
        xre[k] = fr - ai;
        xim[k] = fi_ + ar;
    }
    tc_fft(xim, xre, N);                        /* Swapped real and imaginary arguments give the inverse FFT (see modem_dsp.h). The F result is in xre, the A result is in xim. */
    int64_t e = 0;
    for (int i = 0; i < TC_CHIRP_N; i++) e += (int64_t)buf[b0 + i] * buf[b0 + i];
    for (int32_t i = 0; i < count; i++) {
        float en = (float)e * (1.f / 1073741824.f);
        if (en < 1e-12f) en = 1e-12f;
        for (int p = 0; p < 2; p++) {
            float cc = (p ? xim[i] : xre[i]) * (1.f / N);
            step(&fi[p], p, b0 + i, cc / tc_dsp_sqrt(en * tpl_energy[p]), cs, nc);
        }
        if (b0 + i + TC_CHIRP_N < len)
            e += (int64_t)buf[b0 + i + TC_CHIRP_N] * buf[b0 + i + TC_CHIRP_N] - (int64_t)buf[b0 + i] * buf[b0 + i];
    }
}

int mrx_chirp_search(const int16_t *buf, int len, int final, mrx_cand *out) {
    if (len <= TC_CHIRP_N) return 0;
    tc_dsp_init();
    if (!tpl_ready) make_templates();
    int32_t total = len - TC_CHIRP_N + 1;
    finder fi[2] = { {0, 0, 0, 0.f, 0}, {0, 0, 0, 0.f, 0} };
    cand cs[MAXC];
    int nc = 0;
    for (int32_t b0 = 0; b0 < total; b0 += BLOCK) {
        int32_t count = total - b0 < BLOCK ? total - b0 : BLOCK, done = b0 + count;
        block(buf, len, b0, count, fi, cs, &nc);
        for (int p = 0; p < 2; p++) if (fi[p].act && done >= fi[p].s + TC_CHIRP_N / 2) emit(&fi[p], p, cs, &nc);
        cand c0;
        if (first_merged(cs, nc, &c0)) {
            int32_t limit = c0.pos + TC_CHIRP_N / 2;
            if (done >= limit && !(fi[0].act && fi[0].s < limit) && !(fi[1].act && fi[1].s < limit)) {
                out->pos = c0.pos; out->pid = c0.pid;
                return 1;
            }
        }
    }
    for (int p = 0; p < 2; p++) if (fi[p].act && final) emit(&fi[p], p, cs, &nc);
    cand c0;
    if (final && first_merged(cs, nc, &c0)) { out->pos = c0.pos; out->pid = c0.pid; return 1; }
    return (nc || fi[0].act || fi[1].act) ? -1 : 0;
}
