enum { TITLE, COUNT, RACE, DONE, FILM_, CAREER_, WON_ };        /* FILM_: the title before the menu. WON_: the last rival is beaten. */
enum { NRACE = 4, NTAXI = 6, NSAVE = LEN(WAYS) * 2 * NTUNE * NLEVEL };
#define SLOT (((way_no * 2 + way_back) * NTUNE + tune) * NLEVEL + level)
enum { NK = NRACE + NTAXI };
#define NPLAY LEN(WAYS)
static int lost;
#define LAPM (STEP * (float)NN)
enum { LAPS_MAX = 3 };
static int way_no, way_back, way_is = -1;
#define LAPS (WAYS[way_no].laps)
#define SLOT_WAY (way_no * 2 + way_back)
static Car K[NK];                                   /* 0 the player, then the rivals, then the taxis */
static int nr = NRACE;
INL int here(int i) { return i < nr || (i >= NRACE && i < NRACE + WAYS[way_no].taxis && nr > 1); }
static float finish(void) { const float e = WAYS[way_no].end; return e > 0 ? e : LAPM * (float)LAPS; }
static int mode, mt, race_t, tick, manual, place_now, last_lap_t, style, note_t, big_t, sweep, tune, level = SPORT, gas_auto, best_cs[NSAVE]; static float foc_now = 230, back_now = 2.9f, shake_v, blur_v, drift_m, cam_fs, cam_fc = 1, help_v; static const char *note, *big;
static int ev_hit, ev_go, ev_count, ev_scrape;
static u32 race_seed;
static Tune car[NRACE]; static u8 model[NRACE]; static Driver drv[NRACE];
static const char *const NAME[NRACE] = {"YOU", "DUKE", "TESSA", "BIG LEE"};
static const Skill SKILL[NRACE] = {
    {.grip = 0.93f, .brake = 0.93f, .late = 3, .nitro = 1},
    {.grip = 0.86f, .brake = 0.90f, .sway = 0.8f, .err = 0.20f, .start = 0.7f, .block = 0, .nerve = 0.6f, .late = 5, .nitro = 0},
    {.grip = 0.84f, .brake = 0.84f, .sway = 0.4f, .err = 0.05f, .start = 0.4f, .block = 0, .nerve = 0.3f, .late = 4, .nitro = 2, .slide = 1},
    {.grip = 0.83f, .brake = 0.80f, .sway = 0.5f, .err = 0.07f, .start = 0.3f, .block = 0.7f, .nerve = 0.4f, .late = 4, .nitro = 1},
};
static Skill who[NRACE]; static const char *name_[NRACE];
static int career_on, career;
static int *best_at(void); static void looks(u8 *l), racer_new(int i), career_finish(void), career_time(void), career_home(void), career_go(int what), career_menu(const Keys *k), career_enter(void), career_won(void), say(const char *s); static int plan_key(void), neon_of(int i), engine_sound(void);
#define BEST (*best_at())
static int looks_key(void) { u8 l[3]; looks(l); return l[0] | l[1] << 2 | l[2] << 4 | (career_on ? l[tune] : level) << 6; }
static float bend(float s) { s = way(s) / STEP; int i = (int)s; float t = s - (float)i; i %= NN; return (nd[i].r + (nd[(i + 1) % NN].r - nd[i].r) * t) / STEP; }
static void say(const char *s) { note = s; note_t = 40; }
static void bump(float hard) { if (hard > shake_v) shake_v = hard; ev_hit = (int)(hard * 40); }
static Place road_find(Car *c) {
    Place p = place(c->s, 0); const float s0 = c->s;
    for (int q = 0; q < 2; q++) { const float dx = c->x - p.x, dz = c->z - p.z, o = dx * p.c - dz * p.s; c->s = way(c->s + clampf((dx * p.s + dz * p.c) / (1 - clampf(o * bend(c->s), -0.5f, 0.5f)), -12, 12)); p = place(c->s, 0); }
    c->o = (c->x - p.x) * p.c - (c->z - p.z) * p.s; float d = c->s - s0; if (d > LAPM / 2) d -= LAPM; if (d < -LAPM / 2) d += LAPM; c->dist += d;
    c->y_slope = p.slope * (p.s * c->fs + p.c * c->fc); c->h = angle_of(c->fs * p.c - c->fc * p.s, c->fs * p.s + c->fc * p.c) - c->slip; return p;
}
static void road_put(Car *c, float s, float o, float v) { const Place p = place(s, o); car_at(c, p.x, p.z, p.s, p.c, v); c->s = way(s); c->o = o; c->h = 0; }
/* px: right of the middle. pf: ahead of the middle. */
static void push_at(Car *c, float px, float pf, float nx, float nz, float j) { c->vx += nx * j; c->vz += nz * j; c->r += (pf * (nx * c->fc - nz * c->fs) - px * (nx * c->fs + nz * c->fc)) * j / 1.6f; }
static void speed_at(const Car *c, float px, float pf, float *x, float *z) { const float a = c->r * pf, b = -c->r * px; *x = c->vx + c->fc * a + c->fs * b; *z = c->vz - c->fs * a + c->fc * b; }
#define WALL_HIT 0.7f
#define WALL_RUB 10.0f
enum { HW = 88, HL = 210 };
static float walls(Car *c, const Place *p) {
    float hard = 0; const float s = c->fs * p->c - c->fc * p->s, co = c->fs * p->s + c->fc * p->c;
    for (int side = -1; side < 2; side += 2) {
        const float w = wall_at(c->s, side); if (c->o * (float)side < w - 2.4f) continue;
        float out = 0, px = 0, pf = 0; for (int e = -1; e < 2; e += 2) for (int f = -1; f < 2; f += 2) { const float x = (float)(e * HW) * 0.01f, y = (float)(f * HL) * 0.01f, d = (c->o + x * co + y * s) * (float)side - w; if (d > out + 0.05f) { out = d; px = x; pf = y; } else if (d > 0 && d > out - 0.05f) { out = fmax1(out, d); px = (px + x) * 0.5f; pf = (pf + y) * 0.5f; } }
        if (out <= 0) continue;
        const float nx = -p->c * (float)side, nz = p->s * (float)side; float x, z; speed_at(c, px, pf, &x, &z); const float vn = x * nx + z * nz, step = fmin1(out, 0.25f + fmax1(0, -vn) * DT); c->x += nx * step; c->z += nz * step; c->o -= (float)side * step;
        if (vn < 0) { const float arm = pf * (nx * c->fc - nz * c->fs) - px * (nx * c->fs + nz * c->fc), j = -vn * 1.12f / (1 + arm * arm / 1.6f); push_at(c, px, pf, nx, nz, j); hard = fmax1(hard, -vn); }
        { const float along = c->vx * p->s + c->vz * p->c, loss = clampf(along, -1, 1) * fmin1(fabs1(along), hard * WALL_HIT + WALL_RUB * DT); c->vx -= p->s * loss; c->vz -= p->c * loss; }
        c->r *= 0.86f; c->charge = 0;
    }
    return hard;
}
static void unpin(Car *c, const Place *p) {
    if (!c->gas_on || c->brake_on || c->hand_on || c->v > 6) return; const float s = c->fs * p->c - c->fc * p->s, co = c->fs * p->s + c->fc * p->c, side = c->o > 0 ? 1 : -1, in = s * side, reach = fabs1(co) * (float)HW * 0.01f + fabs1(s) * (float)HL * 0.01f;
    if (in < -0.12f || c->o * side + reach < wall_at(c->s, side > 0 ? 1 : -1) - 0.3f) return;
    const float a = -side * (co < 0.5f ? 2.6f : 0.8f + 2.1f * fmax1(0, in)) * DT, ns = c->fs + c->fc * a, nc = c->fc - c->fs * a, e = 1 / root(ns * ns + nc * nc); c->fs = ns * e; c->fc = nc * e; c->r = 0;
    const float v = fmax1(c->vx * p->s + c->vz * p->c, 1.5f + 3.5f * fmax1(0, co)); c->vx = p->s * v; c->vz = p->c * v;
}
static float meet(Car *a, Car *b) {
    const float dx = b->x - a->x, dz = b->z - a->z; if (dx * dx + dz * dz > 21) return 0;
    const float L = (float)HL * 0.01f, W2 = (float)HW * 0.01f, c = fabs1(a->fs * b->fs + a->fc * b->fc), s = fabs1(a->fs * b->fc - a->fc * b->fs); float best = 9, nx = 0, nz = 0;
    for (int k = 0; k < 4; k++) { const Car *q = k < 2 ? a : b; const float ax = k & 1 ? q->fc : q->fs, az = k & 1 ? -q->fs : q->fc, d = dx * ax + dz * az, r = k & 1 ? W2 + W2 * c + L * s : L + L * c + W2 * s, in = r - fabs1(d); if (in <= 0) return 0; if (in < best) { best = in; nx = d > 0 ? ax : -ax; nz = d > 0 ? az : -az; } }
    float cx = 0, cz = 0, n = 0; for (int k = 0; k < 2; k++) { const Car *p = k ? b : a, *q = k ? a : b; for (int e = -1; e < 2; e += 2) for (int f = -1; f < 2; f += 2) { const float x = p->x + p->fc * W2 * (float)e + p->fs * L * (float)f, z = p->z - p->fs * W2 * (float)e + p->fc * L * (float)f, ux = x - q->x, uz = z - q->z; if (fabs1(ux * q->fc - uz * q->fs) < W2 + 0.05f && fabs1(ux * q->fs + uz * q->fc) < L + 0.05f) { cx += x; cz += z; n += 1; } } }
    if (n > 0) { cx /= n; cz /= n; } else { cx = (a->x + b->x) * 0.5f; cz = (a->z + b->z) * 0.5f; }
    a->x -= nx * best * 0.5f; a->z -= nz * best * 0.5f; b->x += nx * best * 0.5f; b->z += nz * best * 0.5f;
    const float ax = (cx - a->x) * a->fc - (cz - a->z) * a->fs, af = (cx - a->x) * a->fs + (cz - a->z) * a->fc, bx = (cx - b->x) * b->fc - (cz - b->z) * b->fs, bf = (cx - b->x) * b->fs + (cz - b->z) * b->fc; float ux, uz, wx, wz; speed_at(a, ax, af, &ux, &uz); speed_at(b, bx, bf, &wx, &wz);
    const float vn = (wx - ux) * nx + (wz - uz) * nz; if (vn >= 0) return 0;
    const float ta = af * (nx * a->fc - nz * a->fs) - ax * (nx * a->fs + nz * a->fc), tb = bf * (nx * b->fc - nz * b->fs) - bx * (nx * b->fs + nz * b->fc), j = -vn * 1.2f / (2 + (ta * ta + tb * tb) / 1.6f); push_at(a, ax, af, -nx, -nz, j); push_at(b, bx, bf, nx, nz, j); return -vn;
}
static void unblock(Car *c, const Place *p, int n) {
    if (!c->gas_on || c->brake_on || c->hand_on || c->v > 6) return; const float s = c->fs * p->c - c->fc * p->s, co = c->fs * p->s + c->fc * p->c, W2 = (float)HW * 0.01f, L2 = (float)HL * 0.01f; if (co < 0.3f) return;
    for (int i = 0; i < n; i++) {
        const Car *b = &K[i]; if (b == c || !here(i) || b->v > 3) continue; const float dx = b->x - c->x, dz = b->z - c->z, along = dx * p->s + dz * p->c, across = dx * p->c - dz * p->s, bs = fabs1(b->fs * p->c - b->fc * p->s), bc = fabs1(b->fs * p->s + b->fc * p->c), wide = W2 * (fabs1(co) + bc) + L2 * (fabs1(s) + bs) + 0.1f;
        if (along < 0 || along > L2 * (fabs1(co) + bc) + W2 * (fabs1(s) + bs) + 0.4f || fabs1(across) > wide) continue;
        float to = across > 0 ? -1 : 1; if ((c->o + across) * to + W2 * (1 + bc) + L2 * bs > wall_at(c->s, to > 0 ? 1 : -1) - W2 - 0.9f) to = -to;       /* The room test ignores the car's own angle, so that the chosen side does not change during the turn. */
        const float a = clampf(to * 0.3f - s, -2.6f * DT, 2.6f * DT), ns = c->fs + c->fc * a, nc = c->fc - c->fs * a, e = 1 / root(ns * ns + nc * nc); c->fs = ns * e; c->fc = nc * e; c->r = 0; c->vx = p->s * 0.8f + p->c * to * 3; c->vz = p->c * 0.8f - p->s * to * 3; return;
    }
}
static void places(void) { int p = 1; for (int i = 1; i < nr; i++) p += K[i].done_cs ? !K[0].done_cs || K[i].done_cs < K[0].done_cs : !K[0].done_cs && K[i].dist > K[0].dist; place_now = p; }
static void taxi_put(Car *c) { const float v = c->v, lane = c->lane; const int on = lane < 0; const Place p = place(c->s, lane); car_at(c, p.x, p.z, on ? -p.s : p.s, on ? -p.c : p.c, v); c->o = lane; c->h = on ? 3.1415927f : 0; c->gear = 1; }
static void taxis(void) {
    for (int i = NRACE; i < NK; i++) {
        if (!here(i)) continue; Car *c = &K[i];
        if (c->hit && ++c->lost_t > 240) { int near = 0; for (int q = 0; q < nr; q++) { float e = c->s - K[q].s; if (e < -LAPM / 2) e += LAPM; if (e > LAPM / 2) e -= LAPM; near |= fabs1(e) < 120; } if (!near) { c->v = 13; c->hit = c->lap = c->lost_t = 0; taxi_put(c); } }
        if (c->hit) { const Keys k = {.hand = c->v > 1, .brake = c->fwd > 1}; car_step(c, &k, &TUNE[0]); const Place p = road_find(c); walls(c, &p); }
        else {
            float gap = 99; for (int q = 0; q < NK; q++) if (q != i && fabs1(K[q].o - c->lane) < 2.3f) { float e = (K[q].s - c->s) * (c->lane < 0 ? -1 : 1); if (e < -LAPM / 2) e += LAPM; if (e > LAPM / 2) e -= LAPM; if (e > 0 && (K[q].v < 5 || (q < NRACE && fabs1(K[q].h) < 1.5f && c->lane > 0 && K[q].v < c->v))) gap = fmin1(gap, e); }
            c->v = clampf(c->v + (gap < 5 + c->v * 1.3f ? -9.0f : 3.0f) * DT, 0, 13); c->brake_on = gap < 5 + c->v * 1.3f;
            { float near = 999; for (int q = 0; q < nr; q++) { float e = fabs1(K[q].s - c->s); if (e > LAPM / 2) e = LAPM - e; near = fmin1(near, e); } const float sd = c->lane < 0 ? -1 : 1, to = near < 170 ? wall_at(c->s, c->lane > 0 ? 1 : -1) - 1.25f : 5.6f, now = c->lane * sd; c->lane = (now + clampf(to - now, -1.6f * DT, 1.6f * DT)) * sd; }
            c->s = way(c->s + (c->lane < 0 ? -c->v : c->v) * DT); c->rate_f = c->rate_r = c->v * DT * ROUND; c->turn_f = c->turn_r = part_of(c->turn_f + c->rate_f); taxi_put(c); }
    }
}
static void meet_all(void) {
    for (int i = 0; i < NK; i++) for (int j = i + 1; j < NK; j++) {
        if (!here(i) || !here(j)) continue;
        Car *a = &K[i], *b = &K[j]; const float hard = meet(a, b);
        if (hard > 0) { a->hit = b->hit = 1; if (!i) bump(clampf(hard * 0.3f, 1.2f, 7)); }
        if (i < NRACE && j >= NRACE && fabs1(b->s - a->s) > 200) b->lap &= ~(1 << i);
        if (i < NRACE && j >= NRACE && b->lane < 0 && !b->hit && !(b->lap >> i & 1) && a->v > 30) { float ds = b->s - a->s; if (ds < 0 && ds > -6 && fabs1(b->o - a->o) < 3.3f) { b->lap |= 1 << i; a->nitro = fmin1(1, a->nitro + 0.15f); if (!i) { style += 100; say("+100 CLOSE CALL"); } } }
    }
}
static void lean(Car *c) { c->roll += (-clampf(c->side_a, -20, 20) * 0.0022f - c->wheel * 0.006f - c->roll) * 0.35f; c->pitch += ((c->nos_on ? 0.012f : 0) + clampf(c->long_a, -16, 8) * 0.0010f - c->pitch) * 0.3f; c->lamp = c->brake_on && c->fwd > 1 ? 5 : c->lamp ? c->lamp - 1 : 0; }
static void score_new(void), sound_car(int model, int level);
/* Prepares a race, one part per call, so that the sound continues. race 0: only the cars. Returns 1 when all is ready. */
static int plan_is = -1, prep_on;
static int prep_step(int race) {
    static int part; if (!prep_on) { prep_on = 1; part = 0; }
    if (cars_key != looks_key()) { u8 l[3]; looks(l); cars_step(l, career_on ? l[tune] : level); return 0; }
    if (race && way_is != SLOT_WAY) {
        const int n = part++;
        plan_is = -1; if (n < 5) { if (!city_way(way_no, way_back, n)) { lost = 1; prep_on = 0; return 1; } return 0; }
        if (n == 5)
        { city_new(&WAYS[way_no], way_back); return 0; }
        line_new(WAYS[way_no].line, way_back, WAYS[way_no].end / 6); map_new(); way_is = SLOT_WAY; part = 0; return 0;
    }
    if (race && plan_is != plan_key()) { const int i = part++; racer_new(i); driver_plan(&drv[i], &who[i], &car[i]); if (i == NRACE - 1) plan_is = plan_key(); return 0; }
    prep_on = 0; return 1;
}
static void race_new(void) {
    while (!prep_step(1)) { } if (lost) return;
    score_new(); sound_car(tune, engine_sound());
    race_seed = ru(); drift_m = shake_v = blur_v = help_v = 0; style = race_t = last_lap_t = note_t = big_t = 0; place_now = 1; big = 0;
    for (int i = 0; i < NK; i++) { K[i] = (Car){0}; K[i].gear = 1; K[i].nitro = 1; K[i].manual = i ? 0 : manual; }
    static const float GX[4] = {2.0f, -2.0f, 5.6f, -5.6f}, GS[4] = {-6, -5.5f, -4, -5.5f}; for (int i = 0; i < NRACE; i++) { road_put(&K[i], way(GS[i]), GX[i], 0); K[i].dist = GS[i]; driver_reset(&drv[i], race_seed + (u32)i * 7717); }
    for (int i = NRACE; i < NK; i++) { K[i].s = way((float)(i - NRACE + 1) * LAPM / (float)(WAYS[way_no].taxis + 1) + 60); K[i].s = way(K[i].s + (float)(hash(race_seed + (u32)i * 91) & 127) - 64); K[i].lane = i & 1 ? 5.6f : -5.6f; K[i].v = 13; taxi_put(&K[i]); } cam_fs = K[0].fs; cam_fc = K[0].fc;
}
static void go_mode(int m) { mode = m; mt = 0; }
enum { QUICK_ = 1, LINES = 7 };
static int paused, pause_at;
static int new_ghost, new_tune, menu, page;
#include "score.c"
static void smoke(const Car *c, u32 n) {
    if ((c->rear_x < 1.6f || c->v < 7) && !(c->brake_on && c->v > 30 && n % 3 == 0)) return; const float e = n & 1 ? 0.75f : -0.75f; puff_new(c->x - c->fs * 1.4f + c->fc * e + c->vx * DT * 0.5f, place(c->s, 0).y, c->z - c->fc * 1.4f - c->fs * e + c->vz * DT * 0.5f, clampf(0.5f + c->rear_x * 0.12f, 0.5f, 1));
}
static void follow(void) {
    const Car *c = &K[0]; float s = c->fs, co = c->fc; if (c->v > 2.5f && (c->fwd > 0 || c->v > 9)) { const float k = clampf((c->v - 2.5f) / 6, 0, 1) / c->v; s += (c->vx * k - s * clampf((c->v - 2.5f) / 6, 0, 1)); co += (c->vz * k - co * clampf((c->v - 2.5f) / 6, 0, 1)); }
    s += c->fs * 0.12f; co += c->fc * 0.12f; const float side = cam_fc * s - cam_fs * co, t = (cam_fs * s + cam_fc * co < 0 ? side < 0 ? -0.7f : 0.7f : clampf(side, -0.7f, 0.7f)) * 0.24f, ns = cam_fs + cam_fc * t, nc = cam_fc - cam_fs * t, e = 1 / root(ns * ns + nc * nc); cam_fs = ns * e; cam_fc = nc * e;
}
static void menu_step(const Keys *k) {
    if (k->up) menu = (menu + LINES - 1) % LINES; if (k->down) menu = (menu + 1) % LINES; if (menu == QUICK_ && (k->left_p || k->right_p)) nr = nr > 1 ? 1 : NRACE; if (menu == QUICK_ + 4 && (k->left_p || k->right_p)) gas_auto = !gas_auto; if (menu == QUICK_ + 5 && (k->left_p || k->right_p)) manual = !manual;
    if (menu == QUICK_ + 2 && (k->left_p || k->right_p)) { tune = (tune + (k->left_p ? NTUNE - 1 : 1)) % NTUNE; new_tune = 1; }
    if (menu == QUICK_ + 3 && (k->left_p || k->right_p)) { level = (level + (k->left_p ? NLEVEL - 1 : 1)) % NLEVEL; new_tune = 1; }
    if (menu == QUICK_ + 1 && (k->left_p || k->right_p)) { const int n = NPLAY * 2, q = (SLOT_WAY + (k->left_p ? n - 1 : 1)) % n; way_no = q / 2; way_back = q & 1; new_tune = 1; }
}
static void game_step(const Keys *k) {
    tick++; mt++; ev_hit = ev_go = ev_count = ev_scrape = 0; if (note_t) note_t--; if (big_t && !--big_t) big = 0;
    for (int i = 0; i < NPUFF; i++) if (puff[i].t > 0) puff[i].t -= 0.05f;
    Car *me = &K[0];
    if (mode == TITLE) { sweep++; me->dist = 0; road_put(me, 90 + (float)sweep * 0.55f, 2, 16); me->dist = 0; me->rate_f = me->rate_r = 0.55f * ROUND; me->turn_f = me->turn_r = part_of(me->turn_f + me->rate_f); menu_step(k);
        if (k->start && menu == 0) { career_enter(); return; }
        if (k->start) { race_new(); go_mode(COUNT); } return; }
    if (mode == CAREER_) { sweep++; road_put(me, 90 + (float)sweep * 0.55f, 2, 16); me->dist = 0; me->rate_f = me->rate_r = 0.55f * ROUND; me->turn_f = me->turn_r = part_of(me->turn_f + me->rate_f); career_menu(k); return; }
    if (career && mode == DONE && mt > 75) { if ((k->no || k->start) && career == 2 && place_now == 1) { career_won(); return; } if (k->no) { career_home(); return; } if (k->start) { career_go(career); return; } }
    if (mode == COUNT) {
        if (mt == 1) { static char b[20]; char *p = b; for (const char *q = TUNE[tune].name; *q;) *p++ = *q++; *p++ = ' '; for (const char *q = LEVEL[level].name; *q;) *p++ = *q++; *p = 0; say(b); note_t = 120; }
        static const char *const N[3] = {"3", "2", "1"}; int n = (mt - 40) / 30; me->gas_on = k->gas; me->rpm += ((k->gas ? 1.02f : 0.10f) - me->rpm) * 0.09f;
        if (mt >= 40 && n < 3) { if ((mt - 40) % 30 == 0) ev_count = 1; big = N[n]; big_t = 2; }
        if (n >= 3) { go_mode(RACE); big = "GO!"; big_t = 30; ev_go = 1; if (me->rpm > 0.62f && me->rpm < 0.86f) { me->vx = me->fs * 5; me->vz = me->fc * 5; say("CLEAN START"); style += 100; }
            for (int i = 1; i < nr; i++) if ((float)(hash(race_seed + (u32)i) & 1023) / 1024 < who[i].start) { K[i].vx = K[i].fs * 5; K[i].vz = K[i].fc * 5; } }
        return;
    }
    if (!career && mode == DONE && mt > 75 && k->start) { if (!page) page = 1; else { page = 0; race_new(); go_mode(COUNT); return; } }
    if (!career && mode == DONE && mt > 75 && k->down) { page = 0; race_new(); go_mode(TITLE); return; }
    race_t++; const float was_burst = me->burst_t; Keys kd; if (mode == DONE) { driver_look(&drv[0], &who[0], K, nr > 1 ? NK : 1, 0); drv[0].room = fmin1(26, drv[0].room); kd = drive_by(&drv[0], me, &who[0], &car[0], 0); k = &kd; }
    car_step(me, k, &car[0]); for (int i = 1; i < nr; i++) { driver_look(&drv[i], &who[i], K, NK, i); const Keys q = drive_by(&drv[i], &K[i], &who[i], &car[i], K[i].dist > finish() - (LAPS > 1 ? LAPM : 1200)); car_step(&K[i], &q, &car[i]); }
    taxis(); if (me->exact) { style += 50; say("DEAD ON"); } if (me->burst_t > was_burst) say("PUSH");
    for (int i = 0; i < nr; i++) {
        Car *c = &K[i]; Place p = road_find(c); const float hard = walls(c, &p); unpin(c, &p); unblock(c, &p, NK);
        if (!i && hard > 0) { if (hard > 4 && !c->wall_t) { bump(fmin1(6, 1 + hard * 0.35f)); c->wall_t = 12; } else { ev_scrape = 1; if (c->v > 20) shake_v = fmax1(shake_v, 1); } }
        c->lost_t = fabs1(c->h + c->slip) > 1.75f ? c->lost_t + 1 : 0; if (c->lost_t > 40) { road_put(c, c->s, clampf(c->o, -6, 6), 6); c->lost_t = 0; c->gear = 1; if (!i) { cam_fs = c->fs; cam_fc = c->fc; } }
        if (fabs1(c->slip) > 0.26f && c->v > 14 && fabs1(bend(c->s)) > 0.006f && bend(c->s) * c->slip > 0) c->nitro = fmin1(1, c->nitro + 0.0035f);
        smoke(c, (u32)(tick + i));
        const int lap = (int)(c->dist / LAPM); if (c->dist > 0 && lap > c->lap) { c->lap = lap; const int cs = race_t * 10 / 3; if (!i) { const int l = cs - last_lap_t; if (last_lap_t >= 0) { if (nr == 1) new_ghost |= lap_end(l); static char b[] = "LAP 0:00.00"; const char *q = clock_s(l); for (int j = 0; j < 7; j++) b[4 + j] = q[j]; big = b; big_t = 60; if (!BEST || l < BEST) BEST = l; } last_lap_t = cs; lap_begin(); } }
        if (nr > 1 && c->dist >= finish() && !c->done_cs) c->done_cs = race_t * 10 / 3;
        lean(c);
    }
    meet_all();
    if (mode == RACE) places();
    if (career) career_time();
    if (mode == RACE && me->done_cs) { go_mode(DONE); big = 0;
        if (career) career_finish();
    }
    if (nr == 1 && WAYS[way_no].end && me->dist >= finish()) { const int cs = race_t * 10 / 3; new_ghost |= lap_end(cs); if (!BEST || cs < BEST) BEST = cs; static char b[] = "TIME 0:00.00"; const char *q = clock_s(cs); for (int j = 0; j < 7; j++) b[5 + j] = q[j]; race_new(); go_mode(COUNT); big = b; big_t = 38; return; }
    score_step(last_lap_t < 0 ? -1 : race_t * 10 / 3 - last_lap_t);
    const float sl = fabs1(me->slip); if (sl > 0.20f && me->v > 9) { drift_m += me->v * DT; if (drift_m > 12) { static char b[] = "DRIFT 00"; const int d = imin(99, (int)(sl * 57.3f)); b[6] = (char)('0' + d / 10); b[7] = (char)('0' + d % 10); style += (int)(me->v * sl * 0.35f) + 1; note = b; note_t = 20; } } else drift_m = 0;
    follow(); const float v = me->v; const float fast = clampf((v - 62) / 30, 0, 1.2f);
    foc_now += ((me->nos_on || me->burst_t > 0 ? 176 - 22 * fast : 232 - v * 0.42f - 34 * fast) - foc_now) * 0.12f; back_now += ((me->nos_on ? 3.7f : 3.05f + v * 0.006f) - back_now) * 0.10f; { const float want = me->nos_on ? 0.42f : fast > 0.2f ? 0.08f + 0.22f * fmin1(1, fast) : 0; blur_v += (want - blur_v) * (me->nos_on ? 0.25f : 0.18f); if (blur_v < 0.06f && want < 0.06f) blur_v = 0; }
    shake_v *= 0.84f; if (v > 58 || me->nos_on) shake_v = fmax1(shake_v, (me->nos_on ? 1.0f : 0.5f) + 1.1f * fast);
    help_v += (me->help - help_v) * 0.3f;
}
#define CARD (menu == QUICK_ + 2 || menu == QUICK_ + 3)
/* The wheel look changes slowly, so that a lock under 0.2 s looks like turning. */
typedef struct { float at, rate, slow, blur; int lock; } Seen_wheel;
static void wheel_seen(Seen_wheel *w, float turn, float rate, float along) {
    const float n = SPOKES[cars_level < 0 ? 1 : cars_level], r = fabs1(rate) * n; w->lock = r < 0.01f && along > 1 ? w->lock + 1 : 0;
    if (w->lock > 6) w->rate = fmax1(0, w->rate - fmax1(0.07f, w->rate * 0.4f)); else if (!w->lock) w->rate += (r - w->rate) * (r > w->rate ? 0.5f : 0.35f);
    w->slow += (w->rate - w->slow) * (w->lock > 6 ? 1 : 0.12f); const float to = spokes_blur(w->slow), most = w->lock > 6 ? 3.2f : 0.9f; w->blur += clampf(to - w->blur, -most, most); if (along < 0.5f && r < 0.01f) { w->rate = w->slow = 0; w->at = turn; return; }
    w->at = part_of(w->at + (rate < -0.001f ? -1 : 1) * spokes_on(w->rate) / n);
}
static Wheels wheels_of(int i) {
    static Seen_wheel at[NK][2]; static int when[NK]; static Wheels w[NK]; const Car *c = &K[i]; if (when[i] == tick) return w[i]; if (tick - when[i] > 30 || tick < when[i]) at[i][0] = at[i][1] = (Seen_wheel){.at = c->turn_f}; when[i] = tick;
    wheel_seen(&at[i][0], c->turn_f, c->rate_f, c->v); wheel_seen(&at[i][1], c->turn_r, c->rate_r, c->v); w[i] = (Wheels){.front = at[i][0].at, .rear = at[i][1].at, .blur_f = (u8)(at[i][0].blur + 0.5f), .blur_r = (u8)(at[i][1].blur + 0.5f), .steer = clampf(c->delta, -0.5f, 0.5f)}; return w[i];
}
static void game_view(View *v, Hud *h) {
    const Car *me = &K[0]; const float q = (float)city_rows() / 240, wd = (float)W / 400; const float sc = q < 1 ? fmin1(1, q * 1.12f) : wd < 1 ? 0.80f : 1;
    static const s8 OTHER[NTUNE] = {-52, -42, 48};
    *v = (View){back_now, 1.78f, foc_now * sc, (float)city_rows() * 0.492f, 0, blur_v, shake_v, 0, me->nos_on, cam_fs, cam_fc, 0}; nseen = 0;
    for (int i = 0; i < NK; i++) { if (!here(i)) continue; const Car *c = &K[i]; seen_w[nseen] = wheels_of(i); seen[nseen++] = (Seen){c->s, c->o, (c->h + c->slip) * 0.15915f, c->roll, c->pitch, (u8)(i < NRACE ? model[i] : TAXI), (u8)(c->lamp > 0), (u8)(i >= NRACE || !(career_on ? neon_of(i) : level) ? 0 : i ? career_on || i == 2 : me->nos_on ? 2 : 1), (s8)(i && i < NRACE && model[i] == tune ? OTHER[tune] : 0), 0}; }
    if (nr == 1 && mode == RACE && last_lap_t >= 0) { float gs, go, ga; if (ghost_at(race_t * 10 / 3 - last_lap_t, &gs, &go, &ga)) { seen_w[nseen] = (Wheels){.front = part_of(gs * ROUND), .rear = part_of(gs * ROUND), .blur_f = 8, .blur_r = 8}; seen[nseen] = (Seen){gs, go, ga, 0, 0, (u8)tune, 0, 0, 0, 1}; nseen++; } }
    if (mode == CAREER_) { v->fs = v->fc = 0; v->left = W < 320 ? 0 : 0.24f; v->a = 0.30f + 0.55f * fsin((float)sweep / 420); v->back = 3.3f; v->hz = (float)city_rows() * 0.40f; seen[0].mesh = (u8)tune; seen[0].neon = (u8)neon_of(0); seen[0].brake = 0; nseen = 1; }
    if (mode == TITLE) { v->fs = v->fc = 0; v->left = CARD ? 0.20f : 0; v->a = CARD ? 0.20f + 0.60f * fsin((float)sweep / 300) : 0.42f * fsin((float)sweep / 420); v->back = CARD ? 2.3f : 2.7f; seen[0].mesh = (u8)tune; seen[0].neon = level > 0; seen[0].brake = 0; nseen = 1; }
    if (mode == COUNT) { float t = 1 - clampf((float)mt / 60, 0, 1); v->fs = v->fc = 0; v->a = 0.55f * t * t * (3 - 2 * t); v->back = 2.75f + t * 1.6f; seen[0].brake = 1; }
    if (mode == DONE) { const float t = clampf((float)mt / 70, 0, 1), a = -0.55f * t * t * (3 - 2 * t); v->fs = cam_fs + cam_fc * a; v->fc = cam_fc - cam_fs * a; v->back = back_now + 0.6f * t; }
    static int calm; { int near = 0; for (float u = 0; u < 12 + me->v * 2; u += STEP) near |= fabs1(bend(me->s + u)) > 0.014f; calm = near ? 20 : calm ? calm - 1 : 0; }
    int cs = race_t * 10 / 3 - imax(0, last_lap_t); *h = (Hud){.lap = me->lap + 1, .laps = LAPS, .place = place_now, .cars = nr > 1 ? nr : NRACE, .gear = mode == COUNT ? 0 : me->gear, .kmh = (int)(me->v * 3.6f), .cs = last_lap_t < 0 ? 0 : cs, .best = BEST, .style = style, .rpm = me->rpm, .nitro = me->nitro, .boost = me->boost, .big = big, .note = note_t ? note : 0, .wheel = me->wheel, .help = help_v, .small = mode == RACE && calm > 0};
    if (nr == 1) { h->solo = 2; h->names[0] = "BEST LAP"; h->gap[0] = ghost.cs; h->names[1] = "MEDAL"; h->gap[1] = medal(ghost.cs, 1); h->map[0] = K[0].s; return; }
    h->cs = mode == DONE ? me->done_cs : race_t * 10 / 3; h->lap = imin(LAPS, h->lap); h->best = BEST;
    int ord[NRACE]; for (int i = 0; i < NRACE; i++) ord[i] = i; for (int i = 0; i < nr; i++) for (int j = i + 1; j < nr; j++) { const Car *a = &K[ord[i]], *b = &K[ord[j]]; const int sw = a->done_cs && b->done_cs ? b->done_cs < a->done_cs : b->done_cs ? 1 : a->done_cs ? 0 : b->dist > a->dist; if (sw) { const int t = ord[i]; ord[i] = ord[j]; ord[j] = t; } }
    for (int i = 0; i < nr; i++) { h->names[i] = name_[ord[i]]; if (ord[i] == 0) h->me = i; h->gap[i] = ord[i]; }
    for (int i = 0; i < nr; i++) h->map[i] = K[i].s;
}
