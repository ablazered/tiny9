/* The title screen: short shots of the game's one city, cut to the bars of the music. */
#define BAR 52.174f                                 /* steps in a bar: 138 beats a minute, 4 beats a bar, 30 steps a second */
enum { WHEEL, PASS, ORBIT, FRONT, SIDE, HIGH, RISE, KINDS };
static const u8 KIND_HALVES[KINDS] = {4, 4, 6, 4, 4, 5, 5};       /* length of each kind in half bars, 16 bars in total (the tune twice) */
static const float MARK_AT[2][3] = {{0, 985, 96}, {660, 330, 40}};
/* p: angle, height and distance (each -1 to 1), then camera drift (-1 to -0.5 or 0.5 to 1) */
typedef struct { int site, kind, hero; float p[4]; } Cut; static Cut cut; static float film_dark; static int film_t, film_slot;
static const Site *film_site; static float film_side;
static void spot_of(float o, float f, float *x, float *z) { const float s = film_site->s * 0.001f, c = film_site->c * 0.001f; o *= film_side; *x = film_site->x * 0.1f + f * s + o * c; *z = film_site->z * 0.1f + f * c - o * s; }
/* o: meters to the side of the street's middle. f: meters along the street. v: speed in m/s. */
static void film_car(int k, float o, float f, float d, float v, int back, int brake) {
    const int i = nseen++; const float way_ = back ? -1 : 1, s = film_site->s * 0.001f * way_, c = film_site->c * 0.001f * way_; spot_of(o, f, &at_[i].x, &at_[i].z); at_[i].s = s; at_[i].c = c;
    const float up = (ground(at_[i].x + s * 1.3f, at_[i].z + c * 1.3f) - ground(at_[i].x - s * 1.3f, at_[i].z - c * 1.3f)) / 2.6f; seen[i] = (Seen){0, 0, 0, 0, up, (u8)((cut.hero + k) % NTUNE), (u8)brake, (u8)(cars_level > 0), 0, 0};
    const float n = SPOKES[cars_level < 0 ? 1 : cars_level], one = DT * ROUND * n; float on = (float)film_t * spokes_on(v * one); if (cut.kind == WHEEL && !k) { on = 0; for (int q = 0; q <= film_t; q++) on += spokes_on(fmax1(0, (float)q * DT - 1.2f) * 5.2f * one); }
    const u8 b = (u8)(spokes_blur(v * one) + 0.5f); (void)d; const float turn = part_of(on / n); seen_w[i] = (Wheels){.front = turn, .rear = turn, .blur_f = b, .blur_r = b};
}
/* Camera h above the ground, target th above the ground. zoom 1: race view. up: target's height in the picture, 0.5 is the middle. */
static void film_look(float o, float f, float h, float to, float tf, float th, float zoom, float up) {
    float x, z, tx, tz; spot_of(o, f, &x, &z); spot_of(to, tf, &tx, &tz); if (cut.kind == HIGH) { tx = MARK_AT[film_site->mark][0]; tz = MARK_AT[film_site->mark][1]; }
    const float dx = tx - x, dz = tz - z, n = root(dx * dx + dz * dz) + 0.01f; cam.x = x; cam.z = z; cam.y = ground(x, z) + h; cam.s = dx / n; cam.c = dz / n;
    shot.foc = 230 * zoom * (float)W / 400; shot.hz = (float)H * up + (ground(tx, tz) + th - cam.y) / n * shot.foc;
}
INL float ease(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
static int film_len(int kind) { return (int)((float)KIND_HALVES[kind] * BAR * 0.5f + 0.5f); }
static void film_set(int step) {
    const float t = (float)step * DT, T = (float)film_len(cut.kind) * DT, q = t / T, a = cut.p[0], h = cut.p[1], r = cut.p[2], m = cut.p[3], go = m * (2 * ease(q) - 1); nseen = 0; film_t = step; shot.on = 1; shot.wet = cut.kind != HIGH; shot.lead = 7;
    switch (cut.kind) {
    case WHEEL: {
        const float g = fmax1(0, t - 1.2f), d = g * g * 2.6f, w = ease(d / 6); film_car(0, 5.2f, d, d, g * 5.2f, 0, t < 1.1f); film_car(1, -4.6f, 95 - t * 24, t * 24, 24, 1, 0);
        film_look(2.75f - 0.3f * r, 1.75f + 0.55f * a + 0.35f * go, 0.52f + 0.14f * h, 4.4f + 0.8f * w, 1.25f + d * 1.0f, 0.42f + 0.4f * w, 1.18f, 0.54f); break; }
    case PASS: {
        const float v = 42, f = -92 + t * v; film_car(0, 2.6f, f, f + 92, v, 0, 0); film_car(1, -1.6f, f - 10, f + 92, v, 0, 0); film_car(2, 3.4f, f - 21, f + 92, v, 0, 0);
        film_look(9.6f + 0.4f * r, 0.7f * go, 0.72f + 0.22f * h, -6, clampf(f - 3, -60, 46), 0.95f, 1 + 0.12f * a, 0.58f); break; }
    case ORBIT: {
        const float A = 0.75f + 0.09f * a + 0.13f * go, R = 5.7f + 0.6f * r - 0.5f * q; film_car(0, 4.4f, 0, 0, 0, 0, 0); film_car(1, -5.4f, 100 - t * 27, t * 27, 27, 1, 0);
        film_look(4.4f + R * fsin(A), R * fcos(A), 0.85f + 0.32f * h + 0.25f * q, 4.4f, 0, 0.74f, 1, 0.56f); shot.lead = 0; break; }
    case FRONT: {
        const float v = 32, f = (t - T * 0.5f) * v, d = t * v; film_car(0, -2.0f, f + 1.5f * ease(q), d, v, 0, 0); film_car(1, 2.7f, f - 8 + 2.5f * q, d, v, 0, 0); film_car(2, -1.4f, f - 17, d, v, 0, 0);
        film_look(0.4f + 0.7f * a + 0.8f * go, f + 8.4f + 0.7f * r, 0.72f + 0.2f * h, -0.4f + 0.5f * a, f - 9, 0.95f, 0.94f, 0.55f); shot.lead = 0; break; }
    case SIDE: {
        const float v = 27, f = (t - T * 0.5f) * v, d = t * v; film_car(0, 3.0f, f, d, v, 0, 0); film_car(1, 2.4f, f + 15 - 3 * q, d, v, 0, 0);
        film_look(-2.9f - 0.4f * r, f + 1.1f * a + 1.7f * go, 0.92f + 0.25f * h, 3, f + 0.5f * a + 0.5f * go, 0.82f, 0.88f, 0.60f); break; }
    case HIGH: {
        film_car(0, 3.2f, 26 + t * 21, t * 21, 21, 0, 0); film_car(1, -3.2f, 230 - t * 20, t * 20, 20, 1, 0);
        film_look(2.5f * a, 20 * go, 33 + 5 * h - 3 * q, 0, 0, MARK_AT[film_site->mark][2] - 8 * r, 0.96f + 0.05f * r, 0.36f); break; }
    default: {
        const float d = t * 20 + t * t * 5, v = 20 + 10 * t; film_car(0, 3.1f, 6 + d, d, v, 0, 0); film_car(1, -1.9f, 15 + d, d, v, 0, 0); film_car(2, 2.3f, 25 + d, d, v, 0, 0);
        film_look(-0.4f + 1.2f * a, 3 * q + 0.8f * r, 0.85f + (5.2f + 1.0f * h) * ease(q), 22 * go, 250, 13, 1, 0.42f); break; }
    }
}
static u32 film_seed, film_n; static u32 film_ru(int n) { return hash(film_seed + film_n++ * 7919u) % (u32)n; } static float film_rf(void) { return (float)film_ru(2001) / 1000 - 1; }
static int film_first = -1;
static u8 film_order[KINDS]; static short film_past[24]; static int film_cuts;
static void cut_show(void) { film_site = &SITE[cut.site]; film_side = film_site->side; shot.on = 1; see_read(film_site); film_set(0); }
static void film_next(void) {
    if (film_slot >= KINDS || !film_cuts) {
        const int last = film_cuts ? film_order[KINDS - 2] : -1; int n = 0; film_slot = 0; for (int k = 0; k < KINDS; k++) if (k < HIGH) film_order[n++] = (u8)k;
        for (int i = n - 1; i > 0; i--) { const int j = (int)film_ru(i + 1); const u8 v = film_order[i]; film_order[i] = film_order[j]; film_order[j] = v; }
        for (int i = 1; i < n && (film_order[0] == SIDE || film_order[0] == last); i++) { const u8 v = film_order[0]; film_order[0] = film_order[i]; film_order[i] = v; }
        for (int i = 1; i < n && film_first >= 0; i++) if (film_order[i] == film_first) { film_order[i] = film_order[0]; film_order[0] = (u8)film_first; } film_first = -1;
        const int at = 1 + (int)film_ru(2); for (int i = n; i > at; i--) film_order[i] = film_order[i - 1]; film_order[at] = HIGH; film_order[KINDS - 1] = RISE;
    }
    cut.kind = film_order[film_slot++]; const Site *was = film_cuts ? film_site : 0; int best = -1; float most = -1e9f;
    for (int i = 0; i < nsite; i++) {
        if (SITE[i].kind != cut.kind) continue; float v = (float)film_ru(1000); for (int k = 0; k < imin(film_cuts, LEN(film_past)); k++) if (film_past[k] == i) v -= 1000 * (float)(LEN(film_past) - (film_cuts - 1 - k + LEN(film_past) * 8) % LEN(film_past));
        if (was) { const float dx = (float)(SITE[i].x - was->x) * 0.1f, dz = (float)(SITE[i].z - was->z) * 0.1f; if (dx * dx + dz * dz < 150 * 150) v -= 700; } if (v > most) { most = v; best = i; }
    }
    if (best < 0) return; cut.site = best; film_past[film_cuts % LEN(film_past)] = (short)best; cut.hero = film_cuts ? (cut.hero + 1 + (int)film_ru(2)) % NTUNE : (int)film_ru(NTUNE); film_cuts++;
    for (int i = 0; i < 3; i++) cut.p[i] = film_rf(); cut.p[3] = film_rf(); cut.p[3] = cut.p[3] * 0.5f + (cut.p[3] < 0 ? -0.5f : 0.5f); cut_show();
}
static void film_step(void) {
    if (film_t + 1 >= film_len(cut.kind)) film_next(); else film_set(film_t + 1);
    const float left = (float)(film_len(cut.kind) - film_t) * DT; film_dark = film_slot == 1 ? 1 - ease((float)film_t * DT / 0.6f) : film_slot == KINDS ? 1 - ease(left / 0.5f) : 0;
}
