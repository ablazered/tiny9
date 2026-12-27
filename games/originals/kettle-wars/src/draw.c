/* Draws the picture at one bit per screen pixel (1 is ink). A world cell is 2 x 2 pixels. */
enum { MAXPB = 62, MAXPH = 400 };
static u8 fb[MAXPB * MAXPH], sky[MAXPB * MAXPH], scene[MAXPB * MAXPH];
static u8 *cv = fb;
static int PW, PH, PB;

static void hs(int y, int x0, int x1, int ink) {
    if (y < 0 || y >= PH) return;
    if (x0 < 0) x0 = 0;
    if (x1 >= PW) x1 = PW - 1;
    if (x0 > x1) return;
    u8 *r = cv + y * PB; int a = x0 >> 3, b = x1 >> 3; u8 l = (u8)(255 >> (x0 & 7)), h = (u8)(255 << (7 - (x1 & 7)));
    if (a == b) { l &= h; if (ink) r[a] |= l; else r[a] &= (u8)~l; return; }
    if (ink) { r[a] |= l; for (int i = a + 1; i < b; i++) r[i] = 255; r[b] |= h; } else { r[a] &= (u8)~l; for (int i = a + 1; i < b; i++) r[i] = 0; r[b] &= (u8)~h; }
}
static void dot(int x, int y, int ink) { if (x < 0 || x >= PW || y < 0 || y >= PH) return; u8 *r = cv + y * PB + (x >> 3); if (ink) *r |= (u8)(128 >> (x & 7)); else *r &= (u8)~(128 >> (x & 7)); }
static int flo(float a) { return (int)(a + 4096) - 4096; }
static void run(int y, float l, float r, int ink) { hs(y, flo(l + 0.5f), flo(r - 0.5f), ink); }
static void disc(float cx, float cy, float r, int ink) {
    int y0 = flo(cy - r + 0.5f), y1 = flo(cy + r - 0.5f); float rr = r * r;
    if (y0 < 0) y0 = 0;
    if (y1 >= PH) y1 = PH - 1;
    for (int y = y0; y <= y1; y++) { float d = (float)y + 0.5f - cy, w = rr - d * d; if (w <= 0) continue; w = root(w); run(y, cx - w, cx + w, ink); }
}
static float eA, eB, eD, ei, eh, ecx, ecy;
static void ell_set(float cx, float cy, float rx, float ry, float s, float c) {
    float ix = 1 / (rx * rx), iy = 1 / (ry * ry); eA = c * c * ix + s * s * iy; eB = c * s * (ix - iy); eD = s * s * ix + c * c * iy;
    eh = root(eA / (eA * eD - eB * eB)); ei = 1 / eA; ecx = cx; ecy = cy;
}
static int ell_row(int y, float *l, float *r) {
    float d = (float)y + 0.5f - ecy, q = eB * eB * d * d - eA * (eD * d * d - 1), m = ecx - eB * d * ei;
    if (q <= 0) return 0;
    q = root(q) * ei; *l = m - q; *r = m + q; return 1;
}
static void ell(float cx, float cy, float rx, float ry, float s, float c, int ink) {
    float l, r; ell_set(cx, cy, rx, ry, s, c);
    for (int y = flo(cy - eh), y1 = flo(cy + eh); y <= y1; y++) if (ell_row(y, &l, &r)) run(y, l, r, ink);
}
static void quad(const float *p, int ink) {
    float lo = p[1], hi = p[1];
    for (int i = 1; i < 4; i++) { if (p[i * 2 + 1] < lo) lo = p[i * 2 + 1]; if (p[i * 2 + 1] > hi) hi = p[i * 2 + 1]; }
    for (int y = flo(lo + 0.5f), y1 = flo(hi - 0.5f); y <= y1; y++) {
        float a = 1e9f, b = -1e9f, yy = (float)y + 0.5f;
        for (int i = 0; i < 4; i++) {
            const float *u = p + i * 2, *v = p + (i + 1) % 4 * 2; float ya = u[1], yb = v[1];
            if ((yy < ya) == (yy < yb)) continue;
            float x = u[0] + (v[0] - u[0]) * (yy - ya) / (yb - ya);
            if (x < a) a = x;
            if (x > b) b = x;
        }
        if (b >= a) run(y, a, b, ink);
    }
}
static void bar(float x0, float y0, float x1, float y1, float w, int ink) {
    float dx = x1 - x0, dy = y1 - y0, n = w * 0.5f / root(dx * dx + dy * dy + 0.01f), p[8]; dx *= n; dy *= n;
    p[0] = x0 - dy; p[1] = y0 + dx; p[2] = x1 - dy; p[3] = y1 + dx; p[4] = x1 + dy; p[5] = y1 - dx; p[6] = x0 + dy; p[7] = y0 - dx; quad(p, ink);
}
#define PX(x) (((x) - 1) * 2)
#define PY(y) ((y) * 2)

#include "back.c"

static u32 pool[MAXH];
static u8 wave_at[MAXH];
static int is_solid(int t) { return t == EARTH || t == MUD || t == WOOD || t == ROCK; }
static int blade(int px) { return (int)((u32)(px * 40503 + (px >> 2) * 977) >> 7 & 15); }
static void block(int b, int y, int phase) {
    static const u16 WAVE[8] = {0, 0, 0x0180, 0x0660, 0, 0, 0, 0};
    const u8 *c = &C(1 + b * 8, y), *up = y ? c - STR : c, *dn = c + STR, *dn2 = y + 2 <= GH ? dn + STR : dn;
    u8 *o = scene + y * 2 * PB + b * 2; const u8 *k = sky + y * 2 * PB + b * 2;
    u32 a0, a1, d0, d1, e0, e1, u0, u1;
    __builtin_memcpy(&a0, c, 4); __builtin_memcpy(&a1, c + 4, 4); __builtin_memcpy(&d0, dn, 4); __builtin_memcpy(&d1, dn + 4, 4);
    pool[y] &= ~(1u << b);
    if (!(a0 | a1)) {
        __builtin_memcpy(&e0, dn2, 4); __builtin_memcpy(&e1, dn2 + 4, 4);
        if (!(d0 | d1 | e0 | e1)) { o[0] = k[0]; o[1] = k[1]; o[PB] = k[PB]; o[PB + 1] = k[PB + 1]; return; }
    } else if (a0 == 0x01010101u && a1 == a0 && (d0 & 0x07070707u) == a0 && (d1 & 0x07070707u) == a0 && (c[-1] & TYPE) == EARTH && (c[8] & TYPE) == EARTH) {
        __builtin_memcpy(&u0, up, 4); __builtin_memcpy(&u1, up + 4, 4);
        if ((u0 & 0x07070707u) == a0 && (u1 & 0x07070707u) == a0) { o[0] = o[1] = o[PB] = o[PB + 1] = 255; return; }
    }
    u32 r0 = 0, r1 = 0; const u32 s0 = (u32)k[0] << 8 | k[1], s1 = (u32)k[PB] << 8 | k[PB + 1];
    const u32 w0 = WAVE[(y & 3) * 2], w1 = WAVE[(y & 3) * 2 + 1]; const int sh = phase + (y >> 2) * 5; int wet = 0;
    for (int i = 0; i < 8; i++) {
        const int v = c[i], t = v & TYPE, tu = up[i] & TYPE, td = dn[i] & TYPE, tl = c[i - 1] & TYPE, tr = c[i + 1] & TYPE, px = (b * 8 + i) * 2, bit = 14 - i * 2;
        const int S = is_solid(t), su = is_solid(tu), sd = is_solid(td), sl = is_solid(tl), sr = is_solid(tr);
        int q[4];
        const int bg0 = (int)(s0 >> bit & 3), bg1 = (int)(s1 >> bit & 3);
        if (t == WATER) {
            wet = 1;
            int a = (int)(w0 >> ((px + sh) & 15)) & 1, a2 = (int)(w0 >> ((px + 1 + sh) & 15)) & 1, e = (int)(w1 >> ((px + sh) & 15)) & 1, e2 = (int)(w1 >> ((px + 1 + sh) & 15)) & 1;
            int top = y && tu == AIR, l = tl == AIR, r = tr == AIR, bo = td == AIR;
            q[0] = top | l | a; q[1] = top | r | a2; q[2] = l | bo | e; q[3] = r | bo | e2;
        } else if (t == EARTH) q[0] = q[1] = q[2] = q[3] = !(v & PEBBLE);
        else if (t == MUD) { q[0] = q[1] = q[2] = q[3] = (px >> 1) + y & 1; if (!su) q[0] = q[1] = q[2] = q[3] = 1; }
        else if (t == WOOD) { int seam = (px >> 1) % 7 == 3; q[0] = q[1] = tu != WOOD || seam; q[2] = q[3] = td != WOOD; q[0] |= tl != WOOD; q[2] |= tl != WOOD; q[1] = (tu != WOOD) | (tr != WOOD); q[3] |= tr != WOOD; if (seam) q[2] = 1; }
        else if (t == ROCK) q[0] = q[1] = q[2] = q[3] = 1;
        else if (t == KET) q[0] = q[1] = q[2] = q[3] = 0;
        else {
            q[0] = bg0 >> 1; q[1] = bg0 & 1; q[2] = bg1 >> 1; q[3] = bg1 & 1;
            if (td == EARTH && dn[i] & GRASS) { int g = blade(px), g2 = blade(px + 1); if (g > 3) q[2] = 1; if (g2 > 3) q[3] = 1; if (g > 8) q[0] = 1; if (g2 > 8) q[1] = 1; }
            else if (td == AIR && dn2[i] & GRASS) { if (blade(px) > 12) q[2] = 1; if (blade(px + 1) > 12) q[3] = 1; }
        }
        if (S && t != WOOD) {
            int cu = tu == WATER ? 0 : bg0, cd = td == WATER ? 0 : bg1;
            if (!su && !sl) q[0] = tu == WATER ? 0 : cu >> 1;
            if (!su && !sr) q[1] = tu == WATER ? 0 : cu & 1;
            if (!sd && !sl) q[2] = td == WATER ? 0 : cd >> 1;
            if (!sd && !sr) q[3] = td == WATER ? 0 : cd & 1;
        } else if (t == AIR || t == WATER) {
            if (sd && sl && td != WOOD && tl != WOOD) q[2] = 1;
            if (sd && sr && td != WOOD && tr != WOOD) q[3] = 1;
            if (su && sl && tu != WOOD && tl != WOOD) q[0] = 1;
            if (su && sr && tu != WOOD && tr != WOOD) q[1] = 1;
        }
        r0 = r0 << 2 | (u32)(q[0] << 1 | q[1]); r1 = r1 << 2 | (u32)(q[2] << 1 | q[3]);
    }
    o[0] = (u8)(r0 >> 8); o[1] = (u8)r0; o[PB] = (u8)(r1 >> 8); o[PB + 1] = (u8)r1;
    if (wet) pool[y] |= 1u << b;
}
static void draw_cells(void) {
    for (int y = 0; y < GH; y++) {
        int ph = (tick + (y >> 2) * 3) / 7 & 15; u32 m = dirty[y];
        if (ph != wave_at[y]) { wave_at[y] = (u8)ph; m |= pool[y]; }
        dirty[y] = 0;
        for (int b = 0; m; b++, m >>= 1) if (m & 1) block(b, y, ph);
    }
    __builtin_memcpy(fb, scene, (unsigned)(PB * PH));
}

static void draw_parts(void) {
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < np; i++) {
        const Part *p = &part[i];
        if (p->kind != WATER || p->mass < 2) continue;
        float r = pass ? 3.6f : 5.0f, x = PX(p->x), y = PY(p->y);
        disc(x, y, r, !pass);
        if (p->link && i) {
            const Part *q = p - 1; float dx = q->x - p->x, dy = q->y - p->y, d = dx * dx + dy * dy;
            if (d > 1 && d < 90) bar(x, y, PX(q->x), PY(q->y), r * 2, !pass);
        }
    }
    for (int i = 0; i < np; i++) {
        const Part *p = &part[i]; int x = flo(PX(p->x)), y = flo(PY(p->y));
        if (p->kind == WATER) { if (p->mass < 2) { hs(y, x, x + 1, 1); hs(y + 1, x, x + 1, 1); int d = p->vy > 0 ? -1 : 2; dot(x, y + d, 1); dot(x, y + d * 2 - (d > 0), 1); if (i & 1) dot(x + 1, y + 1, 0); } }
        else { hs(y, x, x + 2, 1); hs(y + 1, x, x + 2, 1); hs(y + 2, x + (i & 1), x + 1, 1); if (p->kind == MUD) dot(x + 1, y + 1, 0); }
    }
}
static void draw_steam(void) {
    for (int g = 1; g >= 0; g--) for (int i = 0; i < npuff; i++) { const Puff *p = &puff[i]; if (p->r >= 1) disc(PX(p->x), PY(p->y), p->r * 2 - 1.4f + (float)g * 1.4f, g); else if (g) disc(PX(p->x), PY(p->y), 1.2f, 1); }
    for (int i = 0; i < npuff; i++) {
        const Puff *p = &puff[i];
        if (p->r < 3 || !p->curl) continue;
        float r = p->r * 1.15f, a = p->curl == 1 ? 0.92f : 0.30f, x = PX(p->x), y = PY(p->y); int n = (int)(r * 2) + 2;
        for (int k = 0; k < n; k++) { float b = a + 0.32f * (float)k / (float)n; int xx = flo(x + r * fcos(b)), yy = flo(y + r * fsin(b)); dot(xx, yy, 1); dot(xx + 1, yy, 1); }
    }
}

#include "pots.c"

static void present(int ox, int oy) { blit(fb, PW, PH, ox, oy, BLIT_OPAQUE); }
