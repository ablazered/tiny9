#include "audio_conv.h"

void t9_resamp_init(t9_resamp *r, uint32_t in_hz, uint32_t out_hz) {
    r->step = (uint32_t)(((uint64_t)in_hz << 24) / out_hz);
    r->frac = T9_RS_ONE;            /* the first output takes the first input */
    r->a = r->b = 0;
}

int t9_resamp_need(const t9_resamp *r, int n_out) {
    return (int)(((uint64_t)r->frac + (uint64_t)(n_out - 1) * r->step) >> 24);
}

void t9_resamp_run(t9_resamp *r, const int16_t *in, int16_t *out, int n_out) {
    for (int k = 0; k < n_out; k++) {
        while (r->frac >= T9_RS_ONE) { r->a = r->b; r->b = *in++; r->frac -= T9_RS_ONE; }
        out[k] = (int16_t)(r->a + (((int64_t)r->b - r->a) * (int64_t)(r->frac >> 8) >> 16));
        r->frac += r->step;
    }
}

void t9_mic_pick(const int32_t *frames, int n, int right, int16_t *out) {
    for (int i = 0; i < n; i++) out[i] = (int16_t)(frames[2 * i + (right != 0)] >> 16);
}

int t9_amp_step(t9_amp *s, int loud, int frames, int rate) {
    if (loud) { s->quiet_frames = 0; s->on = 1; }
    else if (s->on && (s->quiet_frames += (uint32_t)frames) >= (uint32_t)rate * T9_AMP_IDLE_MS / 1000) s->on = 0;
    return s->on;
}
