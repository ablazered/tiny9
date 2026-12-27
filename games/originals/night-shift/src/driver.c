/* Computer driver that reads the road and presses the same buttons as the player. */
static short bend_no[MAXN];
static float line_o[MAXN], line_k[MAXN], line_r[MAXN];    /* Racing line: offset to the right of the road middle (m) and curvature (1/m). line_r is the curvature of the road. */
static float lx[MAXN], lz[MAXN];
static void line_put(int i, float o) { const float s = (float)i * STEP; o = clampf(o, 2.6f - wall_at(s, -1), wall_at(s, 1) - 2.6f); line_o[i] = o; lx[i] = nd[i].x + nd[i].c * o; lz[i] = nd[i].z - nd[i].s * o; }
static float bend3(int a, int b, int c) {
    const float ux = lx[b] - lx[a], uz = lz[b] - lz[a], wx = lx[c] - lx[b], wz = lz[c] - lz[b], ex = lx[c] - lx[a], ez = lz[c] - lz[a]; return 2 * (wx * uz - wz * ux) / root((ux * ux + uz * uz) * (wx * wx + wz * wz) * (ex * ex + ez * ez));
}
/* The racing line is precomputed and stored with the track, because computing it here would stall the picture. */
static void line_new(const short *cm, int back, int e) {
    for (int i = 0; i < NN; i++) line_put(i, cm ? (back ? -(float)cm[(e - i + NN) % NN] : (float)cm[i]) * 0.01f : 0);
    for (int i = 0; i < NN; i++) { line_k[i] = bend3((i + NN - 2) % NN, i, (i + 2) % NN); line_r[i] = nd[i].r / STEP; }
    int no = 0; for (int i = NN - 1; i >= 0; i--) { if (fabs1(line_k[i]) > 0.008f && fabs1(line_k[(i + NN - 1) % NN]) <= 0.008f) no++; bend_no[i] = (short)no; }
}
typedef struct {
    float grip, brake;                              /* Fraction of the tire grip used in a bend, and fraction of the braking distance used. */
    float sway, err;                                /* Wander from the racing line (m). Rate of mistakes in bends, 0 to 1. */
    float start;
    float block, nerve;                             /* How strongly the driver blocks cars from behind, and how closely the driver passes, 0 to 1. */
    int late;                                       /* Reaction delay: steps from seeing to pressing. */
    u8 slide;
    u8 nitro;                                       /* Nitro use: 0 on every straight, 1 saved for the last lap, 2 out of slow bends. */
} Skill;
typedef struct { float top[MAXN], side, back, noise, noise_to, room; Keys q[8]; int qn, bend_at, stuck, calm; u32 seed; } Driver;     /* side: offset from the racing line. back: braking delay, m. room: speed limit that avoids hitting the car ahead. */
INL float side_grip(const Tune *t, float v2) { return (t->grip + t->aero * v2) * fmin1(t->front, t->rear) * 0.965f; }
static void driver_plan(Driver *d, const Skill *k, const Tune *t) {
    for (int i = 0; i < NN; i++) { const float b = fmax1(fabs1(line_k[i]), fmax1(fabs1(line_k[(i + 1) % NN]), 1e-4f)), g = fmin1(t->front, t->rear) * 0.965f * k->grip, a = b - t->aero * g; d->top[i] = a > 1e-3f ? fmin1(FAST(t), root(t->grip * g / a * (1 - (5 + 20 * t->bite) * clampf(b - 0.022f, 0, 0.05f)))) : FAST(t); }
    for (int n = 0; n < 2; n++) for (int i = NN - 1; i >= 0; i--) {
        const float v = d->top[(i + 1) % NN], q = clampf(v * v * fabs1(line_k[i]) / side_grip(t, v * v), 0, 0.98f); d->top[i] = fmin1(d->top[i], root(v * v + 2 * fmin1(t->brake, t->grip) * 0.93f * root(1 - q * q) * k->brake * STEP));
    }
}
static void driver_reset(Driver *d, u32 seed) {
    d->side = d->back = d->noise = d->noise_to = 0; d->room = 999; d->qn = 0; d->bend_at = -1; d->stuck = d->calm = 0; d->seed = seed; for (int i = 0; i < 8; i++) d->q[i] = (Keys){0};
}
INL float at_line(const float *a, float s) { s = way(s) / STEP; const int i = (int)s % NN; return a[i] + (a[(i + 1) % NN] - a[i]) * (s - (float)(int)s); }
static Keys drive_by(Driver *d, const Car *c, const Skill *k, const Tune *t, int last_lap) {
    const float v = fmax1(c->v, 1), g = side_grip(t, v * v), slow_wheel = DT / (1 + v * 0.010f); float s = c->s, o = c->o, h = c->h, wheel = c->wheel, side = c->side_a;
    for (int i = k->late; i > 0; i--) {
        const Keys *q = &d->q[(d->qn - i) & 7]; const float to = (float)(q->right - q->left), rate = (to == 0 || to * wheel < 0 ? t->down : t->up) * slow_wheel; wheel += clampf(to - wheel, -rate, rate); side += (wheel * g - side) * 0.55f;
        h += (side / fmax1(v, 6) - v * at_line(line_r, s)) * DT; s += v * DT; o += v * h * DT;
    }
    h = clampf(h, -0.9f, 0.9f); s = way(s);
    if (d->qn % 45 == 0) d->noise_to = ((float)(hash(d->seed + (u32)d->qn) & 255) / 127.5f - 1) * k->sway; d->noise += clampf(d->noise_to - d->noise, -0.03f, 0.03f);
    { const int no = bend_no[(int)(s / STEP) % NN]; if (no != d->bend_at) { d->bend_at = no; const u32 r = hash(d->seed * 31 + (u32)d->qn); d->back = (float)(r & 1023) / 1024 < k->err ? 5 + (float)(r >> 10 & 1023) / 1024 * 9 : 0; } }
    const float lim = 1.55f, want_o = clampf(at_line(line_o, s) + d->side + d->noise, lim - wall_at(s, -1), wall_at(s, 1) - lim), slope = (at_line(line_o, s + 6) - at_line(line_o, s - 6)) / 12, e = want_o - o, de = v * (slope - h);
    const float acc = v * v * at_line(line_k, s + v * 0.05f) + clampf(e, -3, 3) * 5.5f + de * 4.2f, want = clampf(acc / g, -1, 1);
    Keys r = {0}; const float x = want - wheel; if (x > 0.15f && want > 0.08f) r.right = 1; else if (x < -0.15f && want < -0.08f) r.left = 1;
    const float top = fmin1(d->room, at_line(d->top, s - d->back) * (1 - 0.012f * fabs1(d->side))), slow = c->v - top; if (slow < 0 || c->v < 5) r.gas = 1; else if (slow > 0.8f) r.brake = 1;
    if (!k->slide && r.brake && fabs1(want) > 0.45f && c->rear_x > 0.8f && slow < 6) r.brake = 0;
    if (fabs1(c->slip) > 0.75f || (fabs1(c->slip) > 0.15f && c->slip * want < 0)) { r.left = r.right = 0; if (c->slip * want > 0) { r.brake = 0; r.gas = slow < 2; } }
    { const float far = at_line(d->top, s + v * 1.6f), near = at_line(d->top, s + v * 0.8f); if (fabs1(want) < 0.35f && far > v + 5 && near > v + 5 && fabs1(c->slip) < 0.15f && v > 14 && d->room > v + 4 && (k->nitro != 1 || last_lap) && c->nitro > (c->nos_on ? 0.02f : k->nitro == 2 ? 0.15f : 0.4f)) r.nos = r.gas; }
    if (d->calm) d->calm--;
    if (d->stuck < 0) { d->stuck++; if (d->stuck > -32 && c->fwd > -0.8f) d->stuck = 0; if (!d->stuck) d->calm = 50; r = (Keys){.brake = 1}; if (c->fwd < 0.5f) { r.left = c->h + c->slip > 0.05f; r.right = c->h + c->slip < -0.05f; } } else { d->stuck = c->v < 2.5f && !d->calm ? d->stuck + 1 : 0; if (d->stuck > 20) d->stuck = -40 - (int)(hash(d->seed + (u32)d->qn) & 31); }
    if (c->manual && c->fwd > GTOP[c->gear] * t->top * 0.94f) r.up = 1;
    d->q[d->qn & 7] = r; d->qn++; return d->q[(d->qn - 1 - k->late) & 7];
}
static void driver_look(Driver *d, const Skill *k, const Car *all, int n, int me) {
    const Car *c = &all[me]; const float L = STEP * NN, near_by = 2.75f - 0.45f * k->nerve, plan = at_line(line_o, c->s + c->v * 0.6f); float best = 1e9f, quick = 5, to = 0, lo = 1.6f - wall_at(c->s, -1), hi = wall_at(c->s, 1) - 1.6f; int must = 0, tight = 0; d->room = 999;
    for (int j = 0; j < n; j++) {
        if (j == me) continue;
        const Car *a = &all[j]; float ds = a->s - c->s; if (ds > L / 2) ds -= L; if (ds < -L / 2) ds += L; const float va = a->v * fcos(a->h * 0.15915f), close = c->v - va, wide = near_by + (fabs1(va) < 6 ? clampf(close * 0.025f, 0, 1.1f) + 2 * fmin1(0.5f, fabs1(c->slip)) : 0);
        if (ds > -4.6f && ds < 4.6f) { if (a->o > c->o) hi = fmin1(hi, a->o - wide); else lo = fmax1(lo, a->o + wide); must = 1; tight |= fabs1(va) < 2 && fabs1(a->o - c->o) > 1.85f; }
        else if (ds > 0 && ds < 7.5f && c->v < 7 && va < 2 && fabs1(a->o - c->o - ds * (c->h + c->slip)) < 1.9f) { if (d->stuck >= 0) d->stuck = -45; }
        else if (ds > 0 && ds < 16 + fmax1(0, close) * (fabs1(va) < 6 ? 3.2f : 2.4f)) {
            if (fabs1(va) < 6 && fabs1(a->o - c->o) < wide + 0.4f) d->room = fmin1(d->room, root(24 * 24 + 2 * 8 * fmax1(0, ds - 14)));
            const float tm = ds / fmax1(8, close), sm = c->s + (close > 8 ? c->v * tm : ds), line = at_line(line_o, sm), ao = a->o + a->v * fsin(a->h * 0.15915f) * fmin1(1, tm) * 0.5f;
            if (fabs1(ao - line - d->side) < wide || fabs1(ao - c->o) < wide - 0.5f) { const float l = ao - wide, r = ao + wide, hl = 1.6f - wall_at(sm, -1), hr = wall_at(sm, 1) - 1.6f; const float cl = fabs1(l - c->o) + fabs1(l - line) * 0.5f + 2 * fmax1(0, hl + 1.5f - l) + (l < hl ? 50 : 0), cr = fabs1(r - c->o) + fabs1(r - line) * 0.5f + 2 * fmax1(0, r - hr + 1.5f) + (r > hr ? 50 : 0); const int left = cl < cr; if (ds < best) { quick = fabs1(va) < 6 ? 8 : 5; best = ds; to = (left ? l : r) - line; } must = 1;
                if (fabs1(ao - c->o) < (fabs1(va) < 6 ? wide - 0.7f : 1.95f) && close > 0 && (wide - fabs1(ao - c->o)) * close > (ds - 5) * (fabs1(va) < 6 ? 0.55f : 1)) d->room = fmin1(d->room, va + root(2 * 9 * fmax1(0, ds - 5.2f))); }
        } else if (ds < -4.6f && ds > -16 && close < 0.5f && k->block > 0 && fabs1(at_line(line_k, c->s + c->v)) < 0.004f && !must) to = clampf((a->o - plan) * k->block, -5, 5);
    }
    if (lo > hi && tight) { d->side = c->o - plan; d->room = fmin1(d->room, 12); return; }
    if (lo > hi) lo = hi = (lo + hi) * 0.5f; if (must) to = clampf(plan + to, lo, hi) - plan;
    d->side += clampf(to - d->side, -(must ? quick : 2.2f) * DT, (must ? quick : 2.2f) * DT);
}
