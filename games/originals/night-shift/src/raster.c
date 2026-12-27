/* Textured pieces of the world in camera space (x right, y up from the eye, z ahead, meters). */
typedef struct { float x, y, z, u, v; } P3;
#define NEAR 0.7f
static short cover[FW / 8]; static int covered;
enum { KEY = 1, ADD = 2, WET = 4 };
/* Walls on the ground are drawn nearest first. The highest filled row of each column is kept, so no pixel is drawn twice. */
static short *clipx; static int clip_fill, wall_px;
static float el[2][FH][3]; static float ex[2][FH];

NOINL static void flat_poly(const P3 *q, int n, const Tex *t, int flags) {
    P3 c[10]; int m = 0; float sx[10], sy[10], iz[10];
    for (int i = 0; i < n; i++) {
        const P3 *a = &q[i], *b = &q[(i + 1) % n];
        if (a->z >= NEAR) c[m++] = *a;
        if ((a->z >= NEAR) != (b->z >= NEAR)) { float k = (NEAR - a->z) / (b->z - a->z); c[m].x = a->x + (b->x - a->x) * k; c[m].y = a->y + (b->y - a->y) * k; c[m].z = NEAR; c[m].u = a->u + (b->u - a->u) * k; c[m].v = a->v + (b->v - a->v) * k; m++; }
    }
    if (m < 3) return;
    float lo = 1e9f, hi = -1e9f, xl = 1e9f, xh = -1e9f, area = 0;
    for (int i = 0; i < m; i++) { iz[i] = rcp(c[i].z); sx[i] = CXF + c[i].x * FOC * iz[i]; sy[i] = HZN - c[i].y * FOC * iz[i]; lo = fmin1(lo, sy[i]); hi = fmax1(hi, sy[i]); xl = fmin1(xl, sx[i]); xh = fmax1(xh, sx[i]); }
    if (hi <= 0 || lo >= (float)H || xh <= 0 || xl >= (float)W) return;
    for (int i = 0; i < m; i++) { int j = i + 1 < m ? i + 1 : 0; area += sx[i] * sy[j] - sx[j] * sy[i]; }
    int y0 = imax(0, flo(lo + 0.5f)), y1 = imin(H, flo(hi + 0.5f));
    if (y0 >= y1) return;
    for (int i = 0; i < m; i++) {
        int j = i + 1 < m ? i + 1 : 0, a = i, b = j, s = (sy[j] > sy[i]) == (area > 0);
        if (sy[a] > sy[b]) { a = j; b = i; }
        int ya = imax(y0, flo(sy[a] + 0.5f)), yb = imin(y1, flo(sy[b] + 0.5f));
        if (ya >= yb) continue;
        float d = rcp(sy[b] - sy[a]), k = (float)ya + 0.5f - sy[a];
        float x = sx[a], dx = (sx[b] - x) * d, w = iz[a], dw = (iz[b] - w) * d, u = c[a].u * w, du = (c[b].u * iz[b] - u) * d, v = c[a].v * w, dv = (c[b].v * iz[b] - v) * d;
        x += dx * k; w += dw * k; u += du * k; v += dv * k;
        for (int y = ya; y < yb; y++, x += dx, w += dw, u += du, v += dv) { ex[s][y] = x; el[s][y][0] = w; el[s][y][1] = u; el[s][y][2] = v; }
    }
    for (int y = y0; y < y1; y++) {
        float xa = ex[0][y], xb = ex[1][y]; int x0 = imax(0, flo(xa + 0.5f)), x1 = imin(W, flo(xb + 0.5f)); if (x0 >= x1) continue;
        float za = rcp(el[0][y][0]), zb = rcp(el[1][y][0]), ua = el[0][y][1] * za, ub = el[1][y][1] * zb, va = el[0][y][2] * za, vb = el[1][y][2] * zb, inv = rcp(xb - xa);
        float du = clampf((ub - ua) * inv, -8000, 8000), dv = clampf((vb - va) * inv, -8000, 8000), per = fmax1(fabs1(du), fabs1(dv)), rowv = za * IFOC * 6;
        int l = 0; float s = fmax1(per, rowv * 0.35f * (float)t->h / 64); while (s > 1.35f && l + 1 < t->n) { s *= 0.5f; l++; }
        float sc = (float)(65536 >> l), k = (float)x0 + 0.5f - xa; int ws = 31 - __builtin_clz((unsigned)(t->w >> l));
        u32 U = (u32)(int)((ua + du * k) * sc), V = (u32)(int)((va + dv * k) * sc), dU = (u32)(int)(du * sc), dV = (u32)(int)(dv * sc), um = (u32)(t->w >> l) - 1, vm = ((u32)(t->h >> l) - 1) << ws;
        const u8 *T = t->m[l]; u8 *d = G + y * FW + x0, *e = d + (x1 - x0);
        (void)flags; int n = (int)(e - d);
        if (fabs1(dv) * sc < 4096 && l == 0 && fabs1(du) < 0.5f && n > 8) {
            if ((__UINTPTR_TYPE__)d & 1) { *d++ = T[(V >> (16 - ws) & vm) | (U >> 16 & um)]; U += dU; n--; }
            const u32 d2 = dU * 2; u16 *q = (u16 *)(void *)d; while (n > 1) { const u8 *L = T + ((V + (dV << 2)) >> (16 - ws) & vm); if (n >= 8) { q[0] = (u16)(L[U >> 16 & um] * 257); U += d2; q[1] = (u16)(L[U >> 16 & um] * 257); U += d2; q[2] = (u16)(L[U >> 16 & um] * 257); U += d2; q[3] = (u16)(L[U >> 16 & um] * 257); U += d2; q += 4; n -= 8; V += dV << 3; } else { for (; n > 1; n -= 2, U += d2) *q++ = (u16)(L[U >> 16 & um] * 257); } }
            if (n) *(u8 *)q = T[(V >> (16 - ws) & vm) | (U >> 16 & um)];
        } else if (fabs1(dv) * sc < 4096) {
            while (n > 0) { const u8 *L = T + ((V + (dV << 2)) >> (16 - ws) & vm); if (n >= 8) { d[0] = L[U >> 16 & um]; U += dU; d[1] = L[U >> 16 & um]; U += dU; d[2] = L[U >> 16 & um]; U += dU; d[3] = L[U >> 16 & um]; U += dU; d[4] = L[U >> 16 & um]; U += dU; d[5] = L[U >> 16 & um]; U += dU; d[6] = L[U >> 16 & um]; U += dU; d[7] = L[U >> 16 & um]; U += dU; d += 8; n -= 8; V += dV << 3; } else { for (; n > 0; n--, U += dU) *d++ = L[U >> 16 & um]; } }
        } else U8 for (; n > 0; n--, d++, U += dU, V += dV) *d = T[(V >> (16 - ws) & vm) | (U >> 16 & um)];
    }
}
/* Upright piece from (xa,za) to (xb,zb). ba, bb, ta, tb: lower and upper edges above the eye. u, v: texels, v from the top down, both wrap. */
NOINL static void wall(float xa, float za, float xb, float zb, float ba, float bb, float ta, float tb, const Tex *t, float ua, float ub, float v0, float v1, int flags) {
    if (za < NEAR && zb < NEAR) return;
    if (za < NEAR) { float k = (NEAR - za) / (zb - za); xa += (xb - xa) * k; ba += (bb - ba) * k; ta += (tb - ta) * k; ua += (ub - ua) * k; za = NEAR; }
    if (zb < NEAR) { float k = (NEAR - zb) / (za - zb); xb += (xa - xb) * k; bb += (ba - bb) * k; tb += (ta - tb) * k; ub += (ua - ub) * k; zb = NEAR; }
    float ia = rcp(za), ib = rcp(zb), sa = CXF + xa * FOC * ia, sb = CXF + xb * FOC * ib;
    if (sa > sb) { float s; 
#define SW(p, q) s = p; p = q; q = s
        SW(sa, sb); SW(ia, ib); SW(ba, bb); SW(ta, tb); SW(ua, ub); }
    int x0 = imax(0, flo(sa + 0.5f)), x1 = imin(W, flo(sb + 0.5f)); if (x0 >= x1) return;
    float inv = rcp(sb - sa), k = (float)x0 + 0.5f - sa, ya = HZN - ta * FOC * ia, yb = HZN - tb * FOC * ib, ca = HZN - ba * FOC * ia, cb = HZN - bb * FOC * ib;
    float dyt = (yb - ya) * inv, dyb = (cb - ca) * inv, yt = ya + dyt * k, yy = ca + dyb * k, uz = ua * ia, duz = (ub * ib - uz) * inv, wz = ia, dwz = (ib - ia) * inv; uz += duz * k; wz += dwz * k;
    if (fmax1(ca, cb) <= 0 || fmin1(ya, yb) >= (float)H) return;
    const float sharp = flags & KEY || t >= &tex[N_CHEV3] ? 2.3f : 1.3f;
    int wide = 0; float uu = 0, duu = 0, dvv = 0; int l = 0;
    for (int x = x0; x < x1; x++, yt += dyt, yy += dyb) {
        if (!wide) {
            float z0 = rcp(wz), z1 = rcp(wz + dwz * 4 > 1e-4f ? wz + dwz * 4 : 1e-4f); uu = uz * z0; duu = ((uz + duz * 4) * z1 - uu) * 0.25f; wide = 4; uz += duz * 4; wz += dwz * 4;
            dvv = (v1 - v0) * rcp(fmax1(yy - yt, 0.5f)); float s = fmax1(fabs1(dvv), fabs1(duu) * 0.9f); l = 0; while (s > sharp && l + 1 < t->n) { s *= 0.5f; l++; }
        }
        wide--;
        int y0 = imax(0, flo(yt + 0.5f)), y1 = imin(H, flo(yy + 0.5f)), tw = t->w >> l, ui = flo(uu) >> l; uu += duu; int two = !(x & 1) && x + 1 < x1 && wide > 0 && fabs1(duu) < 0.55f && !(flags & KEY);
        if (clipx) { if (two && clipx[x] != clipx[x + 1]) two = 0; if (clipx[x] < y1) y1 = clipx[x]; if (y0 >= y1) continue; if (clip_fill) { clipx[x] = (short)y0; if (two) clipx[x + 1] = (short)y0; wall_px += y1 - y0; } }
        if (y0 >= y1) continue;
        ui &= tw - 1; float sc = (float)(65536 >> l); const int th = t->h >> l; const u8 *T = t->m[l] + ui * th;
        u32 V = (u32)(int)((v0 + dvv * ((float)y0 + 0.5f - yt)) * sc), dV = (u32)(int)(dvv * sc), vm = (u32)th - 1; u8 *d = G + y0 * FW + x;
        if (flags & KEY) U8 for (int n = y1 - y0; n > 0; n--, d += FW, V += dV) { int g = T[V >> 16 & vm]; if (g) *d = (u8)g; }
        else if (two) { u16 *q = (u16 *)(void *)d; U8 for (int n = y1 - y0; n > 0; n--, q += FW / 2, V += dV) *q = (u16)(T[V >> 16 & vm] * 257); x++; yt += dyt; yy += dyb; uu += duu; wide--; }
        else U8 for (int n = y1 - y0; n > 0; n--, d += FW, V += dV) *d = T[V >> 16 & vm];
    }
}
static void board3(const Tex *t, float x, float y, float z, float w, float h) {
    if (z < NEAR) return;
    wall(x - w * 0.5f, z, x + w * 0.5f, z, y, y, y + h, y + h, t, 0, (float)t->w - 0.01f, 0, (float)t->h - 0.01f, t->key ? KEY : 0);
}

static u8 blob[32 * 32];
static void blob_new(void) { for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { float dx = ((float)x - 15.5f) / 15.5f, dy = ((float)y - 15.5f) / 15.5f, r = 1 - root(dx * dx + dy * dy); blob[y * 32 + x] = (u8)(r > 0 ? r * r * 127 : 0); } }
NOINL static void halo(float cx, float cy, float rx, float ry, int amp) {                  /* amp: 128 is full brightness, 255 is the maximum */
    int x0 = imax(0, flo(cx - rx)), x1 = imin(W, flo(cx + rx) + 1), y0 = imax(0, flo(cy - ry)), y1 = imin(H, flo(cy + ry) + 1); if (x0 >= x1 || y0 >= y1 || amp < 3) return;
    if (rx > 14) {
        const int a = x0 >> 2, e = (x1 + 3) >> 2; const float kx = 128 / (2 * rx), ky = 32 / (2 * ry); const int dU = (int)(kx * 65536), U0 = (int)(((float)(a * 4) + 2 - cx + rx) * kx * 16384);
        for (int y = y0; y < y1; y++) {
            const int v = (int)(((float)y + 0.5f - cy + ry) * ky); if ((u32)v > 31) continue;
            const u8 *T = blob + v * 32; u32 *d = Gw + y * FWW + a; int U = U0;
            U4 for (int n = e - a; n > 0; n--, d++, U += dU) if ((u32)U < 32u << 16) { const u32 g = (u32)imin(127, T[U >> 16] * amp >> 7); if (g) { const u32 w = *d; *d = add4(w & LO7, g * 0x01010101u) | (w & HI1); } }
        }
        return;
    }
    float kx = 32 / (2 * rx), ky = 32 / (2 * ry); int dU = (int)(kx * 65536), U0 = (int)(((float)x0 + 0.5f - cx + rx) * kx * 65536);
    for (int y = y0; y < y1; y++) {
        int v = (int)(((float)y + 0.5f - cy + ry) * ky); if (v < 0 || v > 31) continue;
        const u8 *T = blob + v * 32; u8 *d = G + y * FW + x0; int U = U0;
        U4 for (int n = x1 - x0; n > 0; n--, d++, U += dU) if ((u32)U < 32u << 16) { int a = T[U >> 16] * amp >> 7; if (a) lit(d, a); }
    }
}
static int clip_l, clip_r;
#define BEHIND if (clipx && xx >= clip_l && xx < clip_r && yy >= clipx[xx]) continue;
NOINL static void bar(float x0, float y0, float x1, float y1, float w, int v) {
    float dx = x1 - x0, dy = y1 - y0; int n = (int)fmax1(fabs1(dx), fabs1(dy)) + 1; if (n > 700) return;
    float k = 1 / (float)n; dx *= k; dy *= k; int r = (int)(w + 0.5f); if (r < 1) r = 1;
    int steep = fabs1(dy) > fabs1(dx);
    for (int i = 0; i <= n; i++, x0 += dx, y0 += dy) { int x = flo(x0), y = flo(y0); for (int j = 0; j < r; j++) { int xx = steep ? x + j - r / 2 : x, yy = steep ? y : y + j - r / 2; if ((u32)xx < (u32)W && (u32)yy < (u32)H) { BEHIND G[yy * FW + xx] = (u8)v; } } }
}
