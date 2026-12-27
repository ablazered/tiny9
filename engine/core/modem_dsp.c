#include "modem_dsp.h"
#include "modem_fec.h"
#include "arena.h"

#define PI_F 3.14159265358979f

#define ctab (tc_mem.rx.ctab)     /* cos(2 pi k / 8192), k = 0..4096 */
static uint8_t ready;

/* Valid for 0 <= a <= pi/4, error below 2e-9. */
static float sin_poly(float a) {
    float a2 = a * a;
    return a * (1.f - a2 * (1.f / 6 - a2 * (1.f / 120 - a2 * (1.f / 5040 - a2 * (1.f / 362880)))));
}
static float cos_poly(float a) {
    float a2 = a * a;
    return 1.f - a2 * (0.5f - a2 * (1.f / 24 - a2 * (1.f / 720 - a2 * (1.f / 40320))));
}

void tc_dsp_sincos(float x, float *s, float *c) {
    if (!(x > -1e9f && x < 1e9f)) x = 0.f;              /* The negated test also catches NaN. */
    x -= (float)(int32_t)x;
    if (x < 0.f) x += 1.f;
    if (x >= 1.f) x = 0.f;
    float t = x * 8.f;
    int o = (int)t;
    float f = t - (float)o, a, S, C;
    if (o & 1) { a = (1.f - f) * (PI_F / 4); S = cos_poly(a); C = sin_poly(a); }
    else       { a = f * (PI_F / 4);         S = sin_poly(a); C = cos_poly(a); }
    switch (o >> 1) {
    case 0: *s = S;  *c = C;  break;
    case 1: *s = C;  *c = -S; break;
    case 2: *s = -S; *c = -C; break;
    default: *s = -C; *c = S; break;
    }
}

float tc_dsp_sqrt(float x) {
    if (!(x > 0.f)) return 0.f;
    if (x > 1e30f) x = 1e30f;
    union { float f; uint32_t u; } v = { x };
    v.u = (v.u >> 1) + 0x1fbd1df5u;
    float y = v.f;
    for (int i = 0; i < 4; i++) y = 0.5f * (y + x / y);
    return y;
}

float tc_dsp_atan2(float y, float x) {
    float ax = x < 0.f ? -x : x, ay = y < 0.f ? -y : y;
    if (!(ax > 0.f) && !(ay > 0.f)) return 0.f;
    int swap = ay > ax;
    float r = swap ? ax / ay : ay / ax;
    for (int i = 0; i < 2; i++) r = r / (1.f + tc_dsp_sqrt(1.f + r * r));      /* atan(r) = 2 atan(r / (1 + sqrt(1 + r^2))) */
    float r2 = r * r;
    float th = 4.f * r * (1.f - r2 * (1.f / 3 - r2 * (1.f / 5 - r2 * (1.f / 7 - r2 * (1.f / 9)))));
    if (swap) th = PI_F / 2 - th;
    if (x < 0.f) th = PI_F - th;
    return y < 0.f ? -th : th;
}

void tc_dsp_init(void) {
    if (ready) return;
    for (int k = 0; k <= 4096; k++) { float s, c; tc_dsp_sincos((float)k * (1.f / 8192), &s, &c); ctab[k] = c; }
    ready = 1;
}

void tc_dsp_forget(void) { ready = 0; }

static float tw_cos(int i) { i &= 8191; return ctab[i > 4096 ? 8192 - i : i]; }
static float tw_sin(int i) { return tw_cos(i + 6144); }

void tc_fft(float *re, float *im, int n) {
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int len = 2; len <= n; len <<= 1) {
        int half = len >> 1, step = TC_FFT_MAX / len;
        for (int k = 0; k < half; k++) {
            float wr = tw_cos(k * step), wi = -tw_sin(k * step);
            for (int i = k; i < n; i += len) {
                int j = i + half;
                float tr = re[j] * wr - im[j] * wi, ti = re[j] * wi + im[j] * wr;
                re[j] = re[i] - tr; im[j] = im[i] - ti;
                re[i] += tr; im[i] += ti;
            }
        }
    }
}

static float ramp(int j) { float s, c; tc_dsp_sincos((float)j * (1.f / 400), &s, &c); return 0.5f - 0.5f * c; }

void tc_chirp(int pid, float *out) {
    int64_t f0 = 500, f1 = pid ? 3400 : 7000;
    for (int i = 0; i < TC_CHIRP_N; i++) {
        /* Integer arithmetic keeps the fraction of the phase exact. float32 is not precise enough for this. */
        int64_t cyc = (f0 * 8000 * i + (f1 - f0) * (int64_t)i * i) % 128000000;
        float s, c;
        tc_dsp_sincos((float)cyc / 128000000.f, &s, &c);
        float w = i < 200 ? ramp(i) : i >= TC_CHIRP_N - 200 ? ramp(TC_CHIRP_N - 1 - i) : 1.f;
        out[i] = w * s;
    }
}

#define DEC_TAPS 61
static float dec_h[DEC_TAPS];
static int16_t dec_ring[64];
static uint32_t dec_idx;
static uint8_t dec_ready;

static float bessel_i0(float x) {
    float term = 1.f, sum = 1.f, q = x * x * 0.25f;
    for (int k = 1; k < 30; k++) { term *= q / (float)(k * k); sum += term; }
    return sum;
}

void tc_dec_reset(void) {
    tc_dsp_init();
    if (!dec_ready) {                       /* The coefficients are from firwin(61, 1/3, window=('kaiser', 5.0)), DC gain 1. */
        float sum = 0.f, i0b = bessel_i0(5.f);
        for (int t = 0; t < DEC_TAPS; t++) {
            int m = t - 30;
            float sinc = 1.f, s, c, u = (float)(2 * t) / 60.f - 1.f;
            if (m) { tc_dsp_sincos((float)m * (1.f / 6), &s, &c); sinc = s / (PI_F * (float)m / 3.f); }
            dec_h[t] = sinc * bessel_i0(5.f * tc_dsp_sqrt(1.f - u * u)) / i0b;
            sum += dec_h[t];
        }
        for (int t = 0; t < DEC_TAPS; t++) dec_h[t] /= sum;
        dec_ready = 1;
    }
    memset(dec_ring, 0, sizeof dec_ring);
    dec_idx = 0;
}

int tc_dec_run(const int16_t *in, int n, int16_t *out) {
    int k = 0;
    for (int i = 0; i < n; i++, dec_idx++) {
        dec_ring[dec_idx & 63] = in[i];
        if (dec_idx < 30 || (dec_idx - 30) % 3) continue;
        float y = 0.f;
        for (int t = 0; t < DEC_TAPS; t++) y += dec_h[t] * (float)dec_ring[(dec_idx - (uint32_t)t) & 63];
        out[k++] = y >= 32767.f ? 32767 : y <= -32768.f ? -32768 : (int16_t)(y >= 0.f ? y + 0.5f : y - 0.5f);
    }
    return k;
}
