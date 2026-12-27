enum { MREAR, MSIDE, MTOP, MWHITE, MBLACK, MWHEEL };
static s8 shine[64 * 64], shine0[64 * 64]; static int lamp_at[3][2]; static u8 clamp_[384];
/* front, rear: wheel angles in turns. steer: radians. blur_f, blur_r: eighths (0 sharp spokes, 8 smeared, 16 disc with faint spokes). */
typedef struct { float front, rear, steer; u8 blur_f, blur_r; } Wheels; static Wheels wheels;
enum { TAXI = 3, NLEVEL = 3 };
static const Mesh *mesh_of[8]; static short mesh_v[8][512][6]; static u16 mesh_t[8][512][5]; static short mesh_nv[8], mesh_nt[8]; static u8 mesh_front[8][512];
static const u8 SPOKES[NLEVEL] = {8, 5, 10};
/* At 30 fps, spokes moving over 1/3 of their spacing per frame seem to stop or turn back. Faster motion is damped. r: step in spokes. */
static float spokes_on(float r) { return r < 0.34f ? r : 0.34f - 0.14f * clampf((r - 0.34f) * 0.4f, 0, 1); }
static float spokes_blur(float r) { return r < 0.8f ? 8 * clampf((r - 0.20f) * 3, 0, 1) : 8 + 8 * clampf((r - 0.8f) * 1.1f, 0, 1); }
          static int cars_level = -1, cars_mark;
static struct { float x, y, z, m, n; } cv[600]; static int car_box[3];
static void shine_base(void);
static void shine_new(void) {
    shine_base();
    for (int i = 0; i < 384; i++) { float g = clampf((float)(i - 128) / 127, 0, 1); g = clampf(g + (g * g * (3 - 2 * g) - g) * 1.5f, 0, 1); clamp_[i] = (u8)imax(1, (int)(g * 127)); }
}
static void shine_base(void) {
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        float ny = (31.5f - (float)y) / 32, nx = ((float)x - 31.5f) / 32, s = -26 + 30 * ny; if (ny > 0.25f && ny < 0.5f) s += 26; if (ny > 0.86f) s += 16; s += 34 * fmax1(0, fabs1(nx) - 0.62f);
        shine0[y * 64 + x] = shine[y * 64 + x] = (s8)clampf(s, -64, 63);
    }
}
static void shine_step(float way) {
    for (int k = 0; k < 3; k++) for (int y = imax(0, lamp_at[k][1] - 3); y < imin(64, lamp_at[k][1] + 3); y++) for (int x = lamp_at[k][0] - 7; x < lamp_at[k][0] + 7; x++) if (x >= 0) shine[y * 64 + x] = shine0[y * 64 + x];
    for (int k = 0; k < 3; k++) {
        float p = way / 30 + (float)k * 0.33f; p -= (float)flo(p); int cy = (int)(50 * p) - 4, cx = k == 1 ? 20 : k ? 44 : 31; lamp_at[k][0] = cx; lamp_at[k][1] = cy;
        for (int y = imax(0, cy - 3); y < imin(64, cy + 3); y++) for (int x = cx - 7; x < cx + 7; x++) { int v = shine[y * 64 + x] + 44 - 4 * (x < cx ? cx - x : x - cx); shine[y * 64 + x] = (s8)imin(63, imax(shine[y * 64 + x], v)); }
    }
}
static float tuv[8][512][3][2];
static void uv_new(void) {
    for (int q = 0; q < 8; q++) for (int i = 0; i < mesh_nt[q]; i++) for (int j = 0; j < 3; j++) {
        const Mesh *me = mesh_of[q]; const float wz = (float)me->wheel * 0.01f, wr = (float)me->radius * 0.01f; const u16 *t = mesh_t[q][i]; const short *p = mesh_v[q][t[j]]; const int m = t[3]; float u = 0, v = 0, vx = p[0] * 0.01f, vy = p[1] * 0.01f, vz = p[2] * 0.01f, w = 1, h = 1;
        if (m == MREAR) { u = 64 + vx * 67.4f; v = 96 - vy * 67.4f; w = 128; h = 96; } else if (m == MSIDE) { u = 80 + vz * 33.3f; v = 48 - vy * 33.3f; w = 160; h = 48; } else if (m == MTOP) { u = 32 + vx * 33.3f; v = 64 - vz * 27.8f; w = 64; h = 128; } else if (m == MWHEEL) { u = 32 + (vz > 0 ? vz - wz : vz + wz) * 31.2f / wr; v = 32 - (vy - wr) * 31.2f / wr; w = h = 64; }
        tuv[q][i][j][0] = clampf(u, 0.1f, w - 1.1f); tuv[q][i][j][1] = clampf(v, 0.1f, h - 1.1f);
    }
}
static void smear_wheel(const u8 *from, u8 *to, float d, int with) {
    static u8 a[2][64 * 64]; memcpy(a[0], from, 64 * 64); int q = 0;
    for (int k = 0; k < 4; k++, d *= 2, q ^= 1) { const int s = (int)(fsin(d) * 65536), c = (int)(fcos(d) * 65536); const u8 *p = a[q]; u8 *o = a[q ^ 1]; for (int y = 0; y < 64; y++) { int u = (32 << 16) + (-32 * c) + (y - 32) * s + 32768, v = (32 << 16) + 32 * s + (y - 32) * c + 32768; for (int x = 0; x < 64; x++, u += c, v -= s, p++, o++) *o = (u8)((*p + a[q][imin(63, imax(0, v >> 16)) * 64 + imin(63, imax(0, u >> 16))]) >> 1); } }
    for (int i = 0; i < 64 * 64; i++) to[i] = (u8)(with ? (a[q][i] + to[i]) >> 1 : a[q][i]);
}
static void wheels_smear(int level) {
    const u8 *const w = ctex[CAR_TEX - 1].m[0]; for (int k = 0; k < 2; k++) { Tex *t = &ctex[CAR_TEX + k]; u8 *o = arena + arena_n; arena_n += 64 * 64; *t = (Tex){.w = 64, .h = 64, .n = 3}; t->m[0] = o; if (k) memcpy(o, ctex[CAR_TEX].m[0], 64 * 64); smear_wheel(w, o, (k ? 1.0f : 0.55f) / 16 / (float)SPOKES[level], k); t->m[1] = half(o, 64, 64, 0); t->m[2] = half(t->m[1], 32, 32, 0); }
}
static const u8 *wheel_tex(int f, int blur) {
    const int k = blur >> 3, part = blur & 7; const u8 *const from = ctex[CAR_TEX - 1 + k].m[0]; if (!part) return from; static u32 mix[2][64 * 16]; static const u8 *was[2]; static u8 is[2]; if (was[f] == from && is[f] == blur) return (const u8 *)mix[f]; was[f] = from; is[f] = (u8)blur;
    const u32 *p = (const u32 *)(const void *)from, *q = (const u32 *)(const void *)ctex[CAR_TEX + k].m[0]; const u32 b = (u32)part, a = 8 - b; for (int i = 0; i < 64 * 16; i++) mix[f][i] = (((p[i] & 0xff00ffu) * a + (q[i] & 0xff00ffu) * b) >> 3 & 0xff00ffu) | (((p[i] >> 8 & 0xff00ffu) * a + (q[i] >> 8 & 0xff00ffu) * b) << 5 & 0xff00ff00u);
    return (const u8 *)mix[f];
}
static void mesh_load(int q) {
    const Mesh *me = mesh_of[q]; const u8 *m = me->m; int n = me->nv; static short other[256];
    for (int i = 0; i < me->nv; i++, m += 7) { short *v = mesh_v[q][i]; v[0] = m[0]; v[1] = m[1]; v[2] = (short)(m[2] | m[3] << 8); for (int k = 0; k < 3; k++) v[3 + k] = (s8)m[4 + k]; if (v[0] == 0 && v[3] == 0) { other[i] = (short)i; continue; } short *w = mesh_v[q][n]; for (int k = 0; k < 6; k++) w[k] = v[k]; w[0] = (short)-w[0]; w[3] = (short)-w[3]; other[i] = (short)n++; }
    for (int i = 0; i < me->nt; i++, m += 4) { u16 *t = mesh_t[q][i * 2], *w = t + 5; for (int k = 0; k < 3; k++) t[k] = m[k]; w[0] = (u16)other[m[0]]; w[1] = (u16)other[m[2]]; w[2] = (u16)other[m[1]]; t[3] = w[3] = m[3] >> 4; t[4] = w[4] = m[3] & 15; }
    mesh_nv[q] = (short)n; mesh_nt[q] = (short)(me->nt * 2);
    memset(mesh_front[q], 0, sizeof mesh_front[q]); for (int i = 0; i < mesh_nt[q]; i++) { const u16 *t = mesh_t[q][i]; if (t[3] == MWHEEL || (t[3] == MBLACK && t[4] == 0)) for (int k = 0; k < 3; k++) if (mesh_v[q][t[k]][2] > 0) mesh_front[q][t[k]] = 1; }
}
/* Loads one part per call, because loading everything at once stalls the sound. Returns 1 when the cars are loaded. */
static int cars_key = -1;
static int cars_step(const u8 *look, int level) {
    static int part; if (cars_level >= 0) { cars_level = cars_key = -1; part = 0; } if (!cars_mark) cars_mark = arena_n; if (!part) arena_n = cars_mark;
    if (part < CAR_TEX) { for (int n = 0; n < 4 && part < CAR_TEX; n++, part++) { const int i = part, q = i < 9 ? look[i / 3] * 9 + i : i < 12 ? NLEVEL * 9 + i - 9 : NLEVEL * 9 + 3 + level; tex_load(&ctex[i], CART[q].b, CART[q].w, CART[q].h, 0); } return 0; }
    for (int i = 0; i < 8; i++) { mesh_of[i] = &MESHES[((i & 3) == TAXI ? NLEVEL * 3 : (i & 3) * NLEVEL + look[i & 3]) * 2 + (i > 3)]; mesh_load(i); }
    wheels_smear(level); uv_new(); cars_level = level; cars_key = look[0] | look[1] << 2 | look[2] << 4 | level << 6; part = 0; return 1;
}
static int car_l, car_r = FW;
#define CAR_L car_l
#define CAR_R imin(car_r, W)
#define FRONT_IN 0.07f
static int wheels_near;
static int body_plain;
static int car_top;
static int half_car;
static int plain;
static void car_tri(int ia, int ib, int ic, const float (*uv)[2], float us, const u8 *T, int tw, int tone) {
    int a = ia, b = ib, c = ic, ka = 0, kb = 1, kc = 2, s;
#define SWI(p, q) s = p; p = q; q = s
    if (cv[b].y < cv[a].y) { SWI(a, b); SWI(ka, kb); } if (cv[c].y < cv[a].y) { SWI(a, c); SWI(ka, kc); } if (cv[c].y < cv[b].y) { SWI(b, c); SWI(kb, kc); }
    const float Ax = cv[a].x, Ay = cv[a].y, Bx = cv[b].x, By = cv[b].y, Cx = cv[c].x, Cy = cv[c].y; const int y0 = imax(car_top, flo(Ay + 0.5f)), ym = flo(By + 0.5f), y1 = imin(H, flo(Cy + 0.5f)); if (y0 >= y1) return;
    const float ax = Bx - Ax, ay = By - Ay, bx = Cx - Ax, by = Cy - Ay; float det = ax * by - bx * ay; if (fabs1(det) < 0.05f) return; det = det > 0 ? rcp(det) : -rcp(-det);
    const float g0 = by * det, g1 = ay * det, g2 = ax * det, g3 = bx * det, oy = (float)y0 + 0.5f - Ay, ox = 0.5f - Ax;
    /* 16.16 fixed point: the value is R + D * x, and R grows by E per row. Wrapping of the sums does not affect the values that are read. */
#define PLANE(R, D, E, va, vb, vc) float D##f = ((vb) - (va)) * g0 - ((vc) - (va)) * g1, E##f = ((vc) - (va)) * g2 - ((vb) - (va)) * g3; if (fabs1(D##f) > 24 || fabs1(E##f) > 24) D##f = E##f = 0;         \
    D = (u32)(int)(D##f * 65536); E = (u32)(int)(E##f * 65536); R = (u32)(int)(((va) + D##f * ox + E##f * oy) * 65536)
    const int small = fabs1(det) > 0.022f;
    u32 M, N, dM = 0, eM = 0, dN = 0, eN = 0; if (small) { M = (u32)(int)((cv[a].m + cv[b].m + cv[c].m) * 21845); N = (u32)(int)((cv[a].n + cv[b].n + cv[c].n) * 21845); }
    else { float p = (cv[b].m - cv[a].m) * g0 - (cv[c].m - cv[a].m) * g1, q = (cv[c].m - cv[a].m) * g2 - (cv[b].m - cv[a].m) * g3; dM = (u32)(int)(p * 65536); eM = (u32)(int)(q * 65536); M = (u32)(int)((cv[a].m + p * ox + q * oy) * 65536); p = (cv[b].n - cv[a].n) * g0 - (cv[c].n - cv[a].n) * g1; q = (cv[c].n - cv[a].n) * g2 - (cv[b].n - cv[a].n) * g3; dN = (u32)(int)(p * 65536); eN = (u32)(int)(q * 65536); N = (u32)(int)((cv[a].n + p * ox + q * oy) * 65536); }
    u32 U = 0, V = 0, dU = 0, dV = 0, eU = 0, eV = 0; if (T) { const float ua = uv[ka][0] * us, ub = uv[kb][0] * us, uc = uv[kc][0] * us, va = uv[ka][1] * us, vb = uv[kb][1] * us, vc = uv[kc][1] * us; PLANE(U, dU, eU, ua, ub, uc); PLANE(V, dV, eV, va, vb, vc); }
    const float sl = bx * rcp(by); int xl = (int)((Ax + sl * oy) * 65536) + 32768, dl = (int)(sl * 65536), xs = 0, ds = 0, left = det < 0;
    if (y0 < ym) { const float q = clampf(ax * rcp(ay), -400, 400); xs = (int)((Ax + q * oy) * 65536) + 32768; ds = (int)(q * 65536); }
    const u8 *CL = clamp_ + 128 + tone; u8 *row = G + y0 * FW; const int um = T ? tw - 1 : 0; (void)um;
    for (int y = y0; y < y1; y++, row += FW, xl += dl, xs += ds, M += eM, N += eN, U += eU, V += eV) {
        if (y == ym || (y == y0 && ym <= y0)) { const float q = Cy - By > 1e-3f ? clampf((Cx - Bx) * rcp(Cy - By), -400, 400) : 0; xs = (int)((Bx + q * ((float)y + 0.5f - By)) * 65536) + 32768; ds = (int)(q * 65536); }
        int x0 = (left ? xl : xs) >> 16, x1 = (left ? xs : xl) >> 16; if (x0 > x1) { s = x0; x0 = x1; x1 = s; } if (x0 < CAR_L) x0 = CAR_L; if (x1 > CAR_R) x1 = CAR_R; if (x0 >= x1) continue;
        u8 *d = row + x0; u32 m = M + dM * (u32)x0, n = N + dN * (u32)x0;
        if (T && (plain || small)) { u32 u = U + dU * (u32)x0, v = V + dV * (u32)x0; const u8 *CF = CL + (plain ? shine0 : shine)[((int)(N + dN * (u32)((x0 + x1) >> 1)) >> 10 & 4032) | (plain ? 31 : (int)(M >> 16 & 63))]; U4 for (int k = x1 - x0; k > 0; k--, d++, u += dU, v += dV) *d = CF[T[((int)v >> 16) * tw + ((int)u >> 16)]]; }
        else if (T) { u32 u = U + dU * (u32)x0, v = V + dV * (u32)x0; U4 for (int k = x1 - x0; k > 0; k--, d++, u += dU, v += dV, m += dM, n += dN) *d = CL[T[((int)v >> 16) * tw + ((int)u >> 16)] + shine[(n >> 10 & 4032) | (m >> 16 & 63)]]; }
        else U4 for (int k = x1 - x0; k > 0; k--, d++, m += dM, n += dN) *d = CL[shine[(n >> 10 & 4032) | (m >> 16 & 63)]];
    }
}
/* x, y: wheel center. ux, uy: center to front end. ax, ay: the same for the arch. back: inner edge offset. r: half height. top: under the wing. */
INL void row_of(float q, float k, float K, float dy, float g, float *l, float *h) { const float o = q * K - dy * dy; if (o <= 0) { *l = 1; *h = 0; return; } const float w = root(o), a = (k * dy - w) * g, b = (k * dy + w) * g; *l = fmin1(a, b); *h = fmax1(a, b); }
static void span(u8 *row, float l, float h, int v) { const int a = imax(CAR_L, flo(l + 0.5f)), b = imin(CAR_R, flo(h + 0.5f)); if (a < b) memset(row + a, v, (unsigned)(b - a)); }
static void wheel_put(float x, float y, float ux, float uy, float ax, float ay, float back, float r, float top, const u8 *T, float s, float c, int blur) {
    static const float RIM[NLEVEL] = {0.68f, 0.80f, 0.82f}; if (fabs1(ux) < 1.5f) ux = ux < 0 ? -1.5f : 1.5f; if (fabs1(ax) < 1.5f) ax = ax < 0 ? -1.5f : 1.5f;
    const float rim = RIM[cars_level < 0 ? 1 : cars_level], out = rim * rim, thin = fmin1(0.24f, 1.5f * rcp(fabs1(ux))), in = (rim - thin) * (rim - thin), iu = ux > 0 ? rcp(ux) : -rcp(-ux), ir = rcp(r), k = uy * ir, ka = ay * ir, K = 1 + k * k, Ka = 1 + ka * ka, dv = iu * k, g = rcp(K) * ux, ga = rcp(Ka) * ax;
    const int y0 = imax(car_top, flo(y - r * top - (top > 1 ? fabs1(ay) : 0))), y1 = imin(H, flo(y + r + fabs1(uy)) + 1), du = (int)((iu * c - dv * s) * 31 * 65536), dw = (int)((dv * c + iu * s) * -31 * 65536);
    for (int j = y0; j < y1; j++) {
        u8 *row = G + j * FW; const float dy = ((float)j + 0.5f - y) * ir; float l, h;
        if (dy < 0) {
            row_of(1.54f, ka, Ka, dy, ga, &l, &h); float l1, h1; row_of(1.20f, ka, Ka, dy, ga, &l1, &h1); const int a = imax(CAR_L, flo(x + l + 0.5f)), b = imin(CAR_R, flo(x + h + 0.5f));
            for (int i = a; i < b; i++) if (!(row[i] & 128) && row[i] < 88) row[i] = 88; span(row, x + l1, x + h1, 0);
        }
        row_of(1, k, K, dy, g, &l, &h); if (l > h) continue; span(row, x + l + fmin1(0, back), x + h + fmax1(0, back), 0);
        row_of(out, k, K, dy, g, &l, &h); if (l > h) continue; span(row, x + l, x + h, 122); row_of(in, k, K, dy, g, &l, &h); if (l > h) continue;
        const int a = imax(CAR_L, flo(x + l + 0.5f)), b = imin(CAR_R, flo(x + h + 0.5f)), base = 8 + imin(8, blur) * (6 - (int)(dy * 10)) / 8; const float u = ((float)a + 0.5f - x) * iu, v = u * k - dy; int tu = (int)((32 + (u * c - v * s) * 31) * 65536), tv = (int)((32 - (v * c + u * s) * 31) * 65536);
        for (int i = a; i < b; i++, tu += du, tv += dw) { const int w = base + T[(tv >> 16 & 63) * 64 + (tu >> 16 & 63)]; row[i] = (u8)(w > 120 ? 120 : w); }
    }
}
/* x, y, z: ground point under the car center, in camera space. a: yaw to the right, in turns. roll, pitch: small slopes. */
NOINL static void car_draw(int mesh, float x, float y, float z, float a, float roll, float pitch, int tone) {
    if ((body_plain && !half_car) || (z > 6.3f && FOC < (half_car ? 17 : 34) * z) || ((OPT & 8 || smeared) && half_car)) mesh += 4;
    const int set = (mesh & 3) * 3; const short (*mv)[6] = (const short (*)[6])mesh_v[mesh]; const u16 (*mt)[5] = (const u16 (*)[5])mesh_t[mesh]; const int nv = mesh_nv[mesh], nt = mesh_nt[mesh]; const float s = fsin(a), c = fcos(a); static short head[128], next[512]; const Mesh *me = mesh_of[mesh]; const float wz_ = (float)me->wheel * 0.01f, hub_ = (float)me->hub * 0.01f; float st = wheels.steer;
    /* near_: 1 right, -1 left, 0 none. Front wheels steer only if their discs stay at least 17 degrees open to view, or as open as without steering. */
    int near_ = 0, disc[2] = {0, 0}; if (wheels_near && !half_car && z > 2.6f && FOC < 95 * z) {
        near_ = x * c - z * s < 0 ? 1 : -1; for (int f = 0; f < 2; f++) {
            const float vx = (float)near_ * (hub_ - (f ? FRONT_IN : 0)), vz = f ? wz_ : -wz_, wx = x + vx * c + vz * s, wz = z + vz * c - vx * s, look = angle_of(wx * c - wz * s, wx * s + wz * c), open_ = -(float)near_ * look; disc[f] = open_ > 0.05f;
            if (f && disc[1]) { const float most = open_ - fmin1(open_, 0.30f); if ((float)near_ * -st > most) st = -(float)near_ * most; }
        }
    }
    const float ss = fsin(st * 0.159155f), sc = fcos(st * 0.159155f); const int turned = fabs1(st) > 0.02f && !half_car;      const float hub = (float)me->hub * 0.01f;
    for (int i = 0; i < nv; i++) {
        const short *p = mv[i]; float px = p[0] * 0.01f, py = p[1] * 0.01f, pz = p[2] * 0.01f, nx = p[3] * 0.01f, ny = p[4] * 0.01f, nz = p[5] * 0.01f;
        if (turned && mesh_front[mesh][i]) { const float hx = px > 0 ? hub - 0.12f : 0.12f - hub, dx = px - hx, dz = pz - wz_; px = hx + dx * sc + dz * ss; pz = wz_ + dz * sc - dx * ss; } else py += px * roll + pz * pitch;
        float wx = x + px * c + pz * s, wz = z + pz * c - px * s, iz = rcp(wz > 0.4f ? wz : 0.4f);
        cv[i].x = CXF + wx * FOC * iz; cv[i].y = HZN - (y + py) * FOC * iz; cv[i].z = wz; float qx = nx * c + nz * s; cv[i].m = 31.5f + clampf(qx + wx * iz * 0.3f, -0.98f, 0.98f) * 32; cv[i].n = 31.5f - clampf(ny + py * iz * 0.6f, -0.98f, 0.98f) * 32;
    }
    for (int i = 0; i < 128; i++) head[i] = -1;
    float bx0 = 1e6f, bx1 = -1e6f, by0 = 1e6f; for (int i = 0; i < nv; i++) { bx0 = fmin1(bx0, cv[i].x); bx1 = fmax1(bx1, cv[i].x); by0 = fmin1(by0, cv[i].y); } car_box[0] = imax(0, (int)bx0); car_box[1] = imin(W, (int)bx1 + 1); car_box[2] = imax(0, (int)by0);
    for (int i = 0; i < nt; i++) {
        const u16 *t = mt[i]; const float X0 = cv[t[0]].x, X1 = cv[t[1]].x, X2 = cv[t[2]].x, Y0 = cv[t[0]].y, Y1 = cv[t[1]].y, Y2 = cv[t[2]].y;
        if ((X1 - X0) * (Y2 - Y0) - (Y1 - Y0) * (X2 - X0) >= 0) continue;
        if (flo(fmin1(Y0, fmin1(Y1, Y2)) + 0.5f) == flo(fmax1(Y0, fmax1(Y1, Y2)) + 0.5f)) continue;
        if (flo(fmin1(X0, fmin1(X1, X2)) + 0.5f) == flo(fmax1(X0, fmax1(X1, X2)) + 0.5f)) continue;
        const float za = cv[t[0]].z, zb = cv[t[1]].z, zc = cv[t[2]].z; if (za < 0.4f || zb < 0.4f || zc < 0.4f) continue;
        int k = (int)(((za + zb + zc) * 0.3333f - z + 2.7f - (float)(t[4] - 1) * 0.12f) * 23); k = k < 0 ? 0 : k > 127 ? 127 : k; next[i] = head[k]; head[k] = (short)i;
    }
    float px = FOC / (z > 1 ? z : 1); plain = px < 20 || (OPT & 4 && !half_car) || ((OPT & 8 || smeared) && half_car); const int l = px > 50 ? 0 : px > 25 ? 1 : px > 12 ? 2 : 3; const float turn[2][2] = {{fsin(wheels.rear), fcos(wheels.rear)}, {fsin(wheels.front), fcos(wheels.front)}};
    const int round_ = px > 95; int near_ok[2] = {0, 0}; if (round_) for (int e = 0; e < 2; e++) for (int f = 0; f < 2; f++) { const float vx = (e ? 1 : -1) * (float)me->hub * 0.01f, vz = f ? wz_ : -wz_, wr = (float)me->radius * 0.01f + 0.15f; if (z + vz * c - vx * s - wr * (fabs1(c) + fabs1(s)) > 0.4f) near_ok[e] |= 1 << f; }
    for (int k = 127; k >= 0; k--) for (int i = head[k]; i >= 0; i = next[i]) {
        const u16 *t = mt[i]; const int m = t[3];
        if ((m == MWHEEL || (m == MBLACK && t[4] == 0)) && near_ && mv[t[0]][0] * near_ > 0 && disc[mv[t[1]][2] > 0]) continue;
        if (m == MWHEEL && round_ && (mv[t[0]][0] > 0 ? near_ok[1] : near_ok[0]) >> (mv[t[1]][2] > 0) & 1) continue;
        if (m == MWHEEL) {
            const int f = mv[t[1]][2] > 0; const Tex *tx = &ctex[CAR_TEX - 1 + (((f ? wheels.blur_f : wheels.blur_r) + 4) >> 3)]; const int ll = imin(px > 100 ? 0 : l + 1, tx->n - 1); float uv[3][2];
            for (int j = 0; j < 3; j++) { const float du = tuv[mesh][i][j][0] - 32, dv = tuv[mesh][i][j][1] - 32; uv[j][0] = clampf(32 + du * turn[f][1] + dv * turn[f][0], 0.1f, 62.9f); uv[j][1] = clampf(32 + dv * turn[f][1] - du * turn[f][0], 0.1f, 62.9f); }
            car_tri(t[0], t[1], t[2], (const float (*)[2])uv, 1 / (float)(1 << ll), tx->m[ll], tx->w >> ll, tone > 0 ? 0 : tone / 2); continue;
        }
        const Tex *tx = m <= MTOP ? &ctex[set + m] : 0; const int ll = tx ? imin(l, tx->n - 1) : 0;
        car_tri(t[0], t[1], t[2], tuv[mesh][i], 1 / (float)(1 << ll), tx ? tx->m[ll] : 0, tx ? tx->w >> ll : 0, tone + (m == MWHITE ? 112 : m == MBLACK ? -20 : m == MREAR && t[4] == 2 ? -26 : 0));
    }
    if (near_) for (int f = 0; f < 2; f++) if (disc[f]) {
        const float hb = (float)me->hub * 0.01f - (f ? FRONT_IN : 0), wr = (float)me->radius * 0.01f, vz = f ? wz_ : -wz_, ts = f ? ss : 0, tc = f ? sc : 1, hx = (float)near_ * (hb - 0.12f + 0.12f * tc), hz = vz - (float)near_ * 0.12f * ts; float q[4][2];
        for (int e = 0; e < 4; e++) { const float lx = e == 1 ? hx + wr * ts : e == 3 ? hx - (float)near_ * 0.20f * tc : hx, lz = e == 1 ? hz + wr * tc : e == 2 ? hz + wr : e == 3 ? hz + (float)near_ * 0.20f * ts : hz, iz = rcp(z + lz * c - lx * s); q[e][0] = CXF + (x + lx * c + lz * s) * FOC * iz; q[e][1] = HZN - (y + wr) * FOC * iz; }
        const int b = f ? wheels.blur_f : wheels.blur_r; wheel_put(q[0][0], q[0][1], q[1][0] - q[0][0], q[1][1] - q[0][1], q[2][0] - q[0][0], q[2][1] - q[0][1], q[3][0] - q[0][0], wr * FOC * rcp(z + hz * c - hx * s), f && (cars_key >> (mesh & 3) * 2 & 3) == 2 ? 0.80f : 1.26f, wheel_tex(f, b), turn[f][0], turn[f][1], b);
    }
    if (px > 95) for (int side = -1; side < 2; side += 2) for (int f = 0; f < 2; f++) {
        enum { NR = 28 }; const float hb = (float)me->hub * 0.01f + 0.004f, wr = (float)me->radius * 0.01f, wz = f ? wz_ : -wz_; float uv[NR + 1][2]; int ok = 1;
        for (int i = 0; i <= NR; i++) { const float a = (float)i / NR, dy = i ? wr * fsin(a) : 0, dz = i ? wr * fcos(a) : 0; float vx = (float)side * hb, vz = wz + dz; if (f && turned) { vx = (float)side * (hb - 0.12f) + (float)side * 0.12f * sc + dz * ss; vz = wz + dz * sc - (float)side * 0.12f * ss; }
            const float wx = x + vx * c + vz * s, z_ = z + vz * c - vx * s; if (z_ < 0.4f) { ok = 0; break; } const float iz = rcp(z_); cv[nv + i].x = CXF + wx * FOC * iz; cv[nv + i].y = HZN - (y + wr + dy) * FOC * iz; cv[nv + i].z = z_; cv[nv + i].m = 31.5f; cv[nv + i].n = 34; const float du = dz * 31.2f / wr, dv = -dy * 31.2f / wr; uv[i][0] = clampf(32 + du * turn[f][1] + dv * turn[f][0], 0.1f, 62.9f); uv[i][1] = clampf(32 + dv * turn[f][1] - du * turn[f][0], 0.1f, 62.9f); }
        if (!ok) continue; const u8 *const T = wheel_tex(f, f ? wheels.blur_f : wheels.blur_r);
        for (int i = 1; i <= NR; i++) { const int a = side > 0 ? i : i % NR + 1, b = side > 0 ? i % NR + 1 : i; const float X0 = cv[nv].x, Y0 = cv[nv].y; if ((cv[nv + a].x - X0) * (cv[nv + b].y - Y0) - (cv[nv + a].y - Y0) * (cv[nv + b].x - X0) >= 0) continue; float w[3][2] = {{uv[0][0], uv[0][1]}, {uv[a][0], uv[a][1]}, {uv[b][0], uv[b][1]}}; car_tri(nv, nv + a, nv + b, (const float (*)[2])w, 1, T, 64, 0); }
    }
}
