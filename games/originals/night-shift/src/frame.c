typedef struct { float s, o, a, roll, pitch; u8 mesh, brake, neon; s8 tone; u8 ghost; } Seen;       /* s: meters along the road, o: offset to the right of the road middle, a: heading relative to the road direction, in turns */
enum { NCAR = 10 }; static Seen seen[NCAR]; static int nseen;
static Wheels seen_w[NCAR];
typedef struct { float back, up, foc, hz, a, blur, shake; int drag, nitro; float fs, fc, left; } View;
static float way(float s) { const float L = STEP * (float)NN; while (s < 0) s += L; while (s >= L) s -= L; return s; }
typedef struct { float x, y, z, s, c, slope; } Place;
static float wall_at(float s, int side) { const int f = NODE[(int)(way(s) / STEP) % NN].flags; return f & F_NARROW ? 7.2f : f & F_TUNNEL ? 8.6f : f & F_DECK ? 8.4f : f & (side > 0 ? F_LEFT : F_RIGHT) ? 9.0f : f & F_UNDER ? 10.2f : 10.4f; }
static Place place(float s, float o) {
    Place p; s = way(s) / STEP; int i = (int)s; if (i >= NN) i = NN - 1; float t = s - (float)i; const int j = i + 1;
    float t2 = t * t, t3 = t2 * t, h0 = 2 * t3 - 3 * t2 + 1, h1 = t3 - 2 * t2 + t, h2 = 1 - h0, h3 = t3 - t2;
    p.x = h0 * nd[i].x + h1 * STEP * nd[i].s + h2 * nd[j].x + h3 * STEP * nd[j].s; p.z = h0 * nd[i].z + h1 * STEP * nd[i].c + h2 * nd[j].z + h3 * STEP * nd[j].c;
    float ss = nd[i].s + (nd[j].s - nd[i].s) * t, cc = nd[i].c + (nd[j].c - nd[i].c) * t, k = 1 / root(ss * ss + cc * cc); p.s = ss * k; p.c = cc * k; p.x += p.c * o; p.z -= p.s * o;
    p.y = nd[i].y + (nd[j].y - nd[i].y) * t; int g = i ? i - 1 : NN - 1; float s0 = nd[j].y - nd[g].y, s1 = nd[(j + 1) % NN].y - nd[i].y; p.slope = (s0 + (s1 - s0) * t) / (2 * STEP); return p;
}
/* Title shot. lead: reach of the light ahead of a car, 0 for no light. */
static struct { int on, wet; float foc, hz, lead; } shot; static struct { float x, z, s, c; } at_[NCAR];
static float ground(float x, float z);
static Place seat(int k) { return shot.on ? (Place){at_[k].x, ground(at_[k].x, at_[k].z), at_[k].z, at_[k].s, at_[k].c, 0} : place(seen[k].s, seen[k].o); }
static void to_cam(const Place *p, float *x, float *y, float *z) { float dx = p->x - cam.x, dz = p->z - cam.z; *x = dx * cam.c - dz * cam.s; *z = dx * cam.s + dz * cam.c; *y = p->y - cam.y; }
/* Bits of parts. 1: the effects of the car on the ground. 2: the car with its lamps. 4: the car without lamps. */
static void car_put(int k, int parts) {
    const Seen *q = &seen[k]; Place p = seat(k); float x, y, z; to_cam(&p, &x, &y, &z); if (z < 1.2f || z > 330) return;
    float hs = p.s * cam.c - p.c * cam.s, hc = p.c * cam.c + p.s * cam.s, a = fabs1(hs) < 0.7f ? hs * (1 + hs * hs / 6) * 0.159155f : (hs > 0 ? 0.25f : -0.25f) - (hs > 0 ? hc : -hc) * 0.159155f; if (hc < 0 && fabs1(hs) < 0.7f) a = 0.5f - a;
    a += q->a; const float f = FOC / z, gx = CXF + x * f, gy = HZN - y * f, facing = fcos(a);
    if (parts & 1) { float w = f * 1.15f, h = fmax1(1, f * 0.16f); for (int yy = imax(0, flo(gy - h)); yy < imin(H, flo(gy + h * 1.5f)); yy++) { float t = ((float)yy - gy) / (h * 1.5f), ww = w * root(fmax1(0, 1 - t * t)); for (int xx = imax(0, flo(gx - ww)); xx < imin(W, flo(gx + ww)); xx++) G[yy * FW + xx] &= 0x87; } }
    if (parts & 1 && q->neon) { const int nv = (int)((q->neon == 2 ? 110 : 255) * (shot.on ? clampf((z - 1) * 0.2f, 0.22f, 0.8f) : 1));      halo(gx, gy + f * 0.06f, f * 2.3f, f * 0.62f, nv); for (int e = -1; e < 2; e += 2) halo(gx + (float)e * f * 0.95f, gy + f * 0.05f, f * 0.55f, f * 0.30f, nv);      }
    wheels = seen_w[k]; if (parts & 2) car_draw(q->mesh, x, y, z, a, q->roll, q->pitch, q->tone);
    if (parts & 4 || z > (OPT & 8 || smeared ? 30 : 70)) return;
    const Mesh *me = mesh_of[q->mesh]; const float tail = (float)me->tail * 0.01f, lamp_x = (float)me->lamp_x * 0.01f, lamp_y = (float)me->lamp_y * 0.01f, s = fsin(a), c = fcos(a), ez = facing > 0 ? tail - 0.02f : -tail - 0.05f, amp = q->brake || facing < 0 ? 1 : 0.55f;
    for (int e = -1; e < 2; e += 2) {
        float lx = (float)e * lamp_x, wx = x + lx * c + ez * s, wz = z + ez * c - lx * s; if (wz < 1.5f) continue;
        float g = FOC / wz, px = CXF + wx * g, py = HZN - (y + (facing > 0 ? lamp_y : 0.6f)) * g, r = g * (facing > 0 ? 0.20f : 0.5f) * (q->brake ? 1.7f : 1) * (z < 9 && !q->brake ? 0.7f : 1); r = fmin1(r, 34); if (parts & 2) halo(px, py, fmax1(r, 2), fmax1(r, 2), (int)(170 * amp)); if (parts & 2 && facing < 0) halo(px, py, r * 3, r * 0.4f, 120);
        if (parts & 1) streak(px, HZN - y * g + g * 0.05f, g * 1.1f, fmax1(1, g * 0.16f), (int)(95 * amp));
    }
}
static void edge_near(int y, int from, int to) {
    const int top = full_at[2], a = imax(full_at[0], from >> 2), e = imin(full_at[1] - 1, to >> 2); const u32 *r[5]; for (int k = 0; k < 5; k++) r[k] = Gw + imin(H - 1, imax(top, y + k - 2)) * FWW; u32 *p = Gw + y * FWW;
#define CAR_IN(w) (~(r[0][w] & r[1][w] & r[2][w] & r[3][w] & r[4][w]) & HI1)
    u32 was = a > full_at[0] ? CAR_IN(a - 1) : 0, is = a <= e ? CAR_IN(a) : 0;
    for (int w = a; w <= e; w++) { const u32 next = w + 1 < full_at[1] ? CAR_IN(w + 1) : 0; if (was | is | next) { const u32 n = (is | is << 8 | is << 16 | is >> 8 | is >> 16 | was >> 24 | was >> 16 | next << 24 | next << 16) & p[w] & HI1; p[w] = (p[w] & ~((n >> 7) * 255)) | n; } was = is; is = next; }
}
static void edge_fill(u8 *p, int from, int to) { for (int x = imax(0, from); x <= imin(W - 1, to); x++) p[x] = 128; }
/* Where the outline jumps by more than 5 dots between rows, each dot is checked so that the gap under a wing stays open. */
static void outline(void) {
    static short l[FH + 4], r[FH + 4]; const int x0 = full_at[0], x1 = full_at[1], y0 = full_at[2] - 2; int low = y0; if (y0 < 0) return;
    for (int y = y0; y < H + 2; y++) {
        l[y] = 9999; r[y] = -9999; if (y < full_at[2] || y >= H) continue;
        const u32 *p = Gw + y * FWW; int a = x0, b = x1 - 1; while (a <= b && (p[a] & HI1) == HI1) a++; if (a > b) continue; while ((p[b] & HI1) == HI1) b--;
        const u32 m = ~p[a] & HI1, n = ~p[b] & HI1; l[y] = (short)(a * 4 + (__builtin_ctz(m) >> 3)); r[y] = (short)(b * 4 + 3 - (__builtin_clz(n) >> 3)); low = y;
    }
    for (int y = y0; y < H; y++) {
        int a = l[y], b = r[y]; for (int k = 1; k < 3; k++) { a = imin(a, l[y + k]); b = imax(b, r[y + k]); if (y - k >= y0) { a = imin(a, l[y - k]); b = imax(b, r[y - k]); } } if (a > b) continue;
        u8 *p = G + y * FW; const int none = l[y] > r[y], u = none ? b : l[y], v = none ? a : r[y];
        if (none) { if (b - a <= 5) edge_fill(p, a - 2, b + 2); else { edge_fill(p, a - 2, a + 2); edge_near(y, a + 3, b - 3); edge_fill(p, b - 2, b + 2); } continue; }
        if (y < y0 + (low - y0) * 3 / 8) { const u32 *g = Gw + y * FWW; const int e = v >> 2; for (int w = (u >> 2) + 1; w < e; w++) { if (!(g[w] & HI1)) continue; const int s = w; while (w < e && g[w] & HI1) w++; edge_near(y, s * 4, w * 4 - 1); } }
        if (u - a <= 5) edge_fill(p, a - 2, u - 1); else { edge_fill(p, a - 2, a + 2); edge_near(y, a + 3, u - 3); edge_fill(p, u - 2, u - 1); }
        if (b - v <= 5) edge_fill(p, v + 1, b + 2); else { edge_fill(p, v + 1, v + 2); edge_near(y, v + 3, b - 3); edge_fill(p, b - 2, b + 2); }
    }
    if ((seen[0].mesh & 3) == 2) { int a = 9999, b = -9999; for (int y = y0 + 2; y < y0 + (low - y0) * 5 / 8; y++) { if (l[y] > r[y]) continue; u8 *p = G + y * FW; for (int x = l[y]; x <= imax(l[y], imin(a - 1, r[y])); x++) if (!(p[x] & 128)) p[x] = 127; for (int x = r[y]; x >= imin(r[y], imax(b + 1, l[y])); x--) if (!(p[x] & 128)) p[x] = 127; a = l[y]; b = r[y]; } }
}
static void mirror(void) {
    const int w = W / 8 + 4, h = 12, x0 = (W / 2 - w) / 2, y0 = 4; u8 *P = (u8 *)half_w;
    for (int y = 0; y < h; y++) { int in = (h - y) / 4; for (int x = in; x < w - in; x++) P[(y0 + y) * FW + x0 + x] = (u8)(y == 0 || y == h - 1 || x == in || x == w - in - 1 ? 110 : P[(imax(34, flo(HZN)) - 34 + y * 4) / 2 * FW + W / 2 - 30 - (x * (W / 2 - 60)) / w] & 127); }
}
static void car_put(int k, int parts);
static int cam_node, dim[2];
static u8 under[64 * 200];
static void ghost_put(int k) {
    Place p = seat(k); float x, y, z; to_cam(&p, &x, &y, &z); if (z < 5 || z > 150) return;
    const float f = FOC / z; const int x0 = imax(1, flo(CXF + (x - 2.4f) * f)), x1 = imin(imin(W - 1, x0 + 200), flo(CXF + (x + 2.4f) * f) + 1), y1 = imin(H - 1, flo(HZN - (y - 0.2f) * f) + 1), y0 = imax(imax(1, y1 - 64), flo(HZN - (y + 1.7f) * f)), n = x1 - x0; if (n < 3 || y1 - y0 < 3) return;
    for (int r = y0; r < y1; r++) { u8 *g = G + r * FW + x0; memcpy(under + (r - y0) * 200, g, (unsigned)n); memset(g, 200, (unsigned)n); }
    car_put(k, 6);
#define BODY(r, c) ((r) >= y0 && (r) < y1 && (c) >= x0 && (c) < x1 && !(G[(r) * FW + (c)] == 200))
    for (int r = y0; r < y1; r++) for (int c = x0; c < x1; c++) { if (!BODY(r, c)) continue; u8 *u = &under[(r - y0) * 200 + c - x0]; const int edge = !BODY(r - 1, c) || !BODY(r + 1, c) || !BODY(r, c - 1) || !BODY(r, c + 1); *u = (u8)(edge ? (*u & 128) | 127 : (*u & 128) | (*u & 127) >> 2); }
    for (int r = y0; r < y1; r++) memcpy(G + r * FW + x0, under + (r - y0) * 200, (unsigned)n);
}
static void cars_at(int i) { for (int k = 1; k < nseen; k++) if ((int)(way(seen[k].s) / STEP) == i) { if (seen[k].ghost) ghost_put(k); else car_put(k, 3); } }
static Place eye(const View *v, int tick) {
    const Seen *me = &seen[0]; Place p = place(me->s, me->o), b = place(me->s - v->back * 0.6f, 0), hd = place(me->s + 4, 0);
    float s = hd.s + hd.c * v->a, c = hd.c - hd.s * v->a, k; if (v->fs != 0 || v->fc != 0) { s = v->fs; c = v->fc; } k = 1 / root(s * s + c * c); cam.s = s * k; cam.c = c * k; (void)b;
    cam.x = p.x - cam.s * (v->back + 2.15f); cam.z = p.z - cam.c * (v->back + 2.15f); Place g = place(me->s - v->back - 2.15f, 0); cam.y = fmax1(p.y - 0.06f, g.y) + v->up;
    { const float o = (cam.x - g.x) * g.c - (cam.z - g.z) * g.s; const int sd = o > 0 ? 1 : -1; const float out = fabs1(o) - wall_at(me->s - v->back - 2.15f, sd) + 0.5f; if (out > 0) { cam.x -= g.c * out * (float)sd; cam.z += g.s * out * (float)sd; } }
    float sl = (hd.y - g.y) / (v->back + 6.15f); FOC = v->foc; HZN = v->hz + sl * FOC * 0.8f; CXF = (float)W * (0.5f - v->left); if (v->shake > 0) { HZN += (float)((int)(hash((u32)tick) & 255) - 128) / 128 * v->shake; CXF += (float)((int)(hash((u32)tick + 991) & 255) - 128) / 128 * v->shake; }
    cam_node = (int)(way(me->s - v->back - 2.15f) / STEP); car_hook = cars_at; return p;
}
static int city_rows(void) { return OPT & 16 && H > 280 ? 240 : H; }
enum { NPUFF = 24 }; static struct { float x, y, z, t, size; } puff[NPUFF]; static int puff_n;
static void puff_new(float x, float y, float z, float size) { puff[puff_n].x = x; puff[puff_n].y = y; puff[puff_n].z = z; puff[puff_n].t = 1; puff[puff_n].size = size; puff_n = (puff_n + 1) % NPUFF; }
static void puffs(void) {
    for (int i = 0; i < NPUFF; i++) { if (puff[i].t <= 0) continue; const float dx = puff[i].x - cam.x, dz = puff[i].z - cam.z, x = dx * cam.c - dz * cam.s, z = dx * cam.s + dz * cam.c; if (z < 1.6f || z > 90) continue;
        const float f = FOC / z, r = f * puff[i].size * (1.7f - puff[i].t); halo(CXF + x * f, HZN - (puff[i].y - cam.y + 0.3f) * f, r, r * 0.62f, (int)(puff[i].t * 120)); }
}
static void around(const Place *p) {
    float l = 1e6f, r = -1e6f, t = 1e6f; int in = 0; for (int i = 0; i < 8; i++) { const float a = i & 1 ? 1.15f : -1.15f, b = i & 2 ? 2.6f : -2.6f, px = p->x + p->c * a + p->s * b, pz = p->z - p->s * a + p->c * b, dx = px - cam.x, dz = pz - cam.z, x = dx * cam.c - dz * cam.s, zz = dx * cam.s + dz * cam.c, k = FOC * rcp(fmax1(zz, 0.5f)), sx = CXF + x * k, sy = HZN - (p->y - cam.y + (i & 4 ? 1.6f : 0)) * k; in |= zz > 0.5f; l = fmin1(l, sx); r = fmax1(r, sx); t = fmin1(t, sy); }
    full_at[0] = imax(0, (int)clampf(l, 0, 9999) >> 2) & ~3; full_at[1] = imin(W >> 2, ((int)clampf(r, 0, 9999) >> 2) + 4 & ~3); full_at[2] = (int)clampf(t, 2, (float)H) & ~1; if (!in || full_at[1] <= full_at[0]) { full_at[0] = full_at[1] = 0; full_at[2] = H; }
}
static void picture(const View *v, const Hud *hud, int tick) {
    const Seen *me = &seen[0]; const Place p = shot.on ? seat(0) : eye(v, tick); if (shot.on) { FOC = shot.foc; HZN = shot.hz; CXF = (float)W * 0.5f; } const float gone = shot.on ? p.x * p.s + p.z * p.c : me->s; float x, y, z; to_cam(&p, &x, &y, &z); const float f = FOC, hz = HZN, cx = CXF, near = f / fmax1(1.5f, z - 2.2f), pipe = (float)mesh_of[me->mesh]->pipe_x * 0.01f, pipe_y = (float)mesh_of[me->mesh]->pipe_y * 0.01f; const int w = W, h0 = H, h = city_rows(); H = h;
    into(half_w); onto_city(); W = w / 2; H = h / 2; FOC = f / 2; HZN = hz / 2; CXF = cx / 2; half_ = half_car = 1;
    beam_off = shot.on; smeared = v->blur > 0.01f; world_draw(cam_node); if (!shot.on) wet(me->s); else if (shot.wet) wet(cam.x * cam.s + cam.z * cam.c); if (v->blur > 0.01f) zoom_blur(v->blur, CXF, HZN);
    if (v->blur > 0.01f && !shot.on) OVER_BLUR(cam_node);
    puffs(); car_put(0, 1);
    if (v->nitro) for (int e = 0; e < 2; e++) { const float l = near * 0.5f * (0.35f + 0.25f * (float)(hash((u32)(tick * 2 + e)) & 255) / 255); halo(CXF + (e ? -0.5f : 0.5f) * pipe * near, HZN - (y + pipe_y) * near * 0.5f, l, l * 0.7f, 90); }
    into(full_w); W = w; H = h; FOC = f; HZN = hz; CXF = cx; half_ = half_car = 0;
    { const float sa = fabs1(fsin(me->a + angle_of(p.s * cam.c - p.c * cam.s, p.c * cam.c + p.s * cam.s) * 0.15915f)), wd = 1.32f + 2.0f * sa; full_at[0] = imax(0, (int)(cx + (x - wd) * near) >> 2) & ~3; full_at[1] = imin(W >> 2, (((int)(cx + (x + wd) * near) >> 2) + 4) & ~3); full_at[2] = imax(2, flo(hz - (y + 1.62f) * near)) & ~1; }
    if (shot.on) around(&p);
    if (shot.on) { const int b = h0 * 11 / 120; car_top = b; full_at[2] = imax(full_at[2], b & ~1); H = imin(h, h0 - b); }
    doubled(full_at[0], full_at[1], full_at[2]); shine_step(gone); body_plain = hud != 0; wheels_near = !shot.on; car_put(0, 2); body_plain = 0; outline(); car_top = 0; H = h;
    if (v->nitro) for (int e = 0; e < 2; e++) { const float fx = cx + (e ? -pipe : pipe) * near, fy = hz - (y + pipe_y) * near, l = 0.30f + 0.2f * (float)(hash((u32)(tick * 2 + e + 50)) & 255) / 255; halo(fx, fy, near * l * 0.8f, near * l * 0.6f, 200); bar(fx, fy, fx, fy + near * l * 0.9f, near * 0.05f, 127); bar(fx - near * l * 0.8f, fy, fx + near * l * 0.8f, fy, near * 0.02f, 127); }
    if (v->drag) mirror();
    H = h0; if (hud) { hud_panels(v->drag ? 0 : hud); if (!v->drag) hud_prepare(hud); }
    if (dim[1] > dim[0]) panel(0, dim[0], W, dim[1]);
    H = h; to_bits(full_at[0], full_at[1], full_at[2]); H = h0; over_new(); black_rows(h, h0);
    if (hud) { if (v->drag) hud_drag(hud); else hud_race(hud); }
}
