#include "font.h"
INL void dot(int x, int y, int ink) { if ((u32)x < (u32)W && (u32)y < (u32)H) { const u8 m = (u8)(128 >> (x & 7)); over_row(y); over8(y * (W >> 3) + (x >> 3), ink ? m : 0, ink ? 0 : m); } }
static void seg(float x0, float y0, float x1, float y1, int w, int ink) {
    float dx = x1 - x0, dy = y1 - y0; int n = (int)fmax1(fabs1(dx), fabs1(dy)) + 1; float k = 1 / (float)n; dx *= k; dy *= k; const int steep = fabs1(dy) > fabs1(dx);
    for (int i = 0; i <= n; i++, x0 += dx, y0 += dy) for (int j = 0; j < w; j++) { int o = j - w / 2; dot(flo(x0) + (steep ? o : 0), flo(y0) + (steep ? 0 : o), ink); }
}
static int glyph(const Font *f, char c) { for (int i = 0; f->s[i]; i++) if (f->s[i] == c) return i; return -1; }
static int text_w(const Font *f, const char *s) { int w = 0; for (; *s; s++) { int g = glyph(f, *s); w += g < 0 ? 4 : f->w[g]; } return w; }
INL void row32(int x, int y, u32 m, int ink) {
    if (!m || (u32)y >= (u32)H || x <= -32 || x >= W) return;
    if (x < 0) { m <<= -x; x = 0; } if (x + 32 > W) m &= ~0u << (x + 32 - W);
    int at = y * (W >> 3) + (x >> 3); const int s = x & 7; u32 a = m >> s; const u8 b = s ? (u8)(m << (8 - s)) : 0; over_row(y);
    for (int e = at + 4; a; a <<= 8, at++) { const u8 v = (u8)(a >> 24); over8(at, ink ? v : 0, ink ? 0 : v); if (at == e) break; }
    if (b) { at = y * (W >> 3) + (x >> 3) + 4; over8(at, ink ? b : 0, ink ? 0 : b); }
}
static int put(const Font *f, const char *s, int x, int y, int align) {
    if (align) x -= align == 1 ? text_w(f, s) / 2 : text_w(f, s);
    for (int pass = 1; pass >= 0; pass--) { int px = x; for (const char *q = s; *q; q++) { int g = glyph(f, *q); if (g < 0) { px += 4; continue; }
        const u32 *b = f->b + g * f->h; if (pass) { u32 up = 0, m = 0, dn = b[0]; for (int r = -1; r <= f->h; r++) { const u32 e = up | m | dn; row32(px - 1, y + r, e | e >> 1 | e >> 2, 1); up = m; m = dn; dn = r + 2 < f->h ? b[r + 2] : 0; } } else for (int r = 0; r < f->h; r++) row32(px, y + r, b[r], 0);
        px += f->w[g]; } }
    return x + text_w(f, s);
}
static const char *num(int v) { static char b[4][12]; static int k; char *p = b[k = (k + 1) & 3] + 11; *p = 0; int n = v < 0 ? -v : v; do *--p = (char)('0' + n % 10); while (n /= 10); if (v < 0) *--p = '-'; return p; }
static const char *clock_s(int cs) { static char b[2][10]; static int k; char *p = b[k ^= 1]; int m = cs / 6000, s = cs / 100 % 60, c = cs % 100; p[0] = (char)('0' + m % 10); p[1] = ':'; p[2] = (char)('0' + s / 10); p[3] = (char)('0' + s % 10); p[4] = '.'; p[5] = (char)('0' + c / 10); p[6] = (char)('0' + c % 10); p[7] = 0; return p; }
static void dim4(u32 *p, int n) { for (; n > 0; n--, p++) *p = *p >> 2 & 0x1f1f1f1fu; }
static void panel(int x0, int y0, int x1, int y1) {
    x0 = imax(0, x0); y0 = imax(0, y0); x1 = imin(W, x1); y1 = imin(H, y1); for (int y = y0 >> 1; y < (y1 + 1) >> 1; y++) dim4(half_w + y * FWW + (x0 >> 3), ((x1 + 7) >> 3) - (x0 >> 3));
    const int a = imax(x0 >> 3 << 1, full_at[0]), b = imin((x1 + 7) >> 3 << 1, full_at[1]); if (a < b) for (int y = imax(y0 & ~1, full_at[2]); y < y1; y++) dim4(full_w + y * FWW + a, b - a);
}
/* Angles are in turns: 0 is right, 0.25 is up. */
static void dial_face(int cx, int cy, float r, int n, float red) {
    const float a0 = 0.64f, span = 0.70f;
    for (int i = 0; i <= n; i++) {
        float t = (float)i / (float)n, a = a0 - span * t, c = fcos(a), s = -fsin(a), l = i % 2 ? r * 0.88f : r * 0.76f; 
        seg((float)cx + c * r, (float)cy + s * r, (float)cx + c * (l - 1), (float)cy + s * (l - 1), 4, 1); seg((float)cx + c * r, (float)cy + s * r, (float)cx + c * l, (float)cy + s * l, i % 2 ? 1 : 2, 0);
    }
    for (int i = 0; i < 40; i++) { float t = (float)i / 40, a = a0 - span * t, b = a0 - span * (t + 0.025f); if (t >= red) { seg((float)cx + fcos(a) * (r + 1), (float)cy - fsin(a) * (r + 1), (float)cx + fcos(b) * (r + 1), (float)cy - fsin(b) * (r + 1), 4, 0); } else seg((float)cx + fcos(a) * (r + 1), (float)cy - fsin(a) * (r + 1), (float)cx + fcos(b) * (r + 1), (float)cy - fsin(b) * (r + 1), 1, 0); }
}
typedef struct { int cx, cy, x, y, w, h; u8 ink[80][11], white[80][11]; } Face; static Face face[2];
static void dial_face(int cx, int cy, float r, int n, float red);
static void face_new(Face *f, int cx, int cy, float r, int n, float red) {
    const int wb = W >> 3, R = (int)r + 5; f->cx = cx; f->cy = cy; f->x = imax(0, (cx - R) >> 3); f->y = imax(0, cy - R); f->w = imin(wb, ((cx + R) >> 3) + 1) - f->x; f->h = imin(H, cy + R) - f->y;
    over_new(); dial_face(cx, cy, r, n, red); for (int y = 0; y < f->h; y++) for (int x = 0; x < f->w; x++) { const int at = (f->y + y) * wb + f->x + x; f->ink[y][x] = fb[0][at]; f->white[y][x] = fb[1][at]; } over_new();
}
static void dial(Face *f, float r, float val, float a0, float span, int needle) {
    for (int y = 0; y < f->h; y++) { const int at = (f->y + y) * (W >> 3) + f->x; over_row(f->y + y); for (int x = 0; x < f->w; x++) over8(at + x, f->ink[y][x], f->white[y][x]); }
    float a = a0 - span * val, c = fcos(a), s = -fsin(a); float x1 = (float)f->cx + c * r * 0.93f, y1 = (float)f->cy + s * r * 0.93f, x0 = (float)f->cx - c * r * 0.18f, y0 = (float)f->cy - s * r * 0.18f; seg(x0, y0, x1, y1, needle + 2, 1); seg(x0, y0, x1, y1, needle, 0);
}
typedef struct { int lap, laps, place, cars, gear, kmh, cs, best; int style; float rpm, nitro, boost; const char *names[4]; int gap[4]; int me; const char *big, *note; float map[4]; float wheel, help; int solo, small; } Hud;
static void disc_dark(int cx, int cy, int r) { for (int y = imax(0, cy - r) & ~1; y < imin(H, cy + r); y += 2) { const int w = (int)root((float)imax(0, r * r - (y + 1 - cy) * (y + 1 - cy))); panel(cx - w, y, cx + w, y + 2); } }
static void hud_panels(const Hud *h) { if (!h) { for (int y = 0; y < H; y += 2) { float d = (float)y - (float)H * 0.5f - 2, q = 176 - root(fmax1(0, 173 * 173 - d * d)); panel((int)q, y, (int)q + 46, y + 2); } panel(W - 100, 4, W, 68); panel(64, 6, 96, 36); disc_dark(W - 26, H - 20, 20); return; } { const int y = 72 - (H < 200 ? 6 : 0) + (H > 280 ? 20 : 0); panel(4, y, 56, y + 66); } disc_dark(W - 38, H - 37, 35); disc_dark(W - 91, H - 24, 19); panel(W - 40, H - 32, W, H); panel(0, 4, 96, 54); panel(W - 108, 4, W, h->small ? 32 : 95); }
/* A map dot is map_q thirtieths of a meter. */
static int map_q = 600, map_x, map_y, map_x0, map_z0;
static void map_new(void) {
    int x0 = 32767, x1 = -32768, z0 = 32767, z1 = -32768; for (int i = 0; i < NN; i++) { x0 = imin(x0, NODE[i].x); x1 = imax(x1, NODE[i].x); z0 = imin(z0, NODE[i].z); z1 = imax(z1, NODE[i].z); }
    map_q = imax(imax((x1 - x0) / 41, (z1 - z0) / 55), 1) + 1; map_x0 = x0; map_z0 = z0; map_x = 30 - (x1 - x0) / map_q / 2; map_y = 104 + (z1 - z0) / map_q / 2;
}
static void map_dot(float s, int big) { const int i = (int)(s / 6) % NN, x = map_x + (NODE[i].x - map_x0) / map_q, y = map_y - (NODE[i].z - map_z0) / map_q - (H < 200 ? 6 : 0) + (H > 280 ? 20 : 0); row32(x - big, y, 0xc0000000u, 0); if (big) for (int k = -big - 1; k <= big + 2; k++) row32(x - big - 1, y + k, k < -big || k > big + 1 ? 0xf8000000u : 0x84000000u >> (big > 1 ? 0 : 1), 1); if (big) for (int k = -big; k <= big; k++) row32(x - big, y + k, big > 1 ? 0xf8000000u : 0xe0000000u, 0); }
typedef struct { short x, y, w, h; u8 ink[100][14], white[100][14]; } Over; static Over over_[3]; static u32 over_key;
static void hud_words(const Hud *h) {
    int x = put(&BIG, num(h->lap), 26, 4, 0); if (!h->solo) { put(&SML, "/", x + 2, 6, 0); put(&SML, num(h->laps), x + 8, 6, 0); } put(&SML, h->solo ? "LAP" : "LAPS", x + 4, 17, 0);
    put(&SML, "TIME", 6, 31, 0); put(&SML, "BEST", 6, 42, 0); put(&SML, h->best ? clock_s(h->best) : "-:--.--", 88, 42, 2);
    if (h->solo == 2) {
        static const char *const M[4] = {"-", "GOLD", "SILVER", "BRONZE"}; put(&SML, h->names[0], W - 98, 8, 0); put(&MID, h->gap[0] ? clock_s(h->gap[0]) : "-:--.--", W - 5, 20, 2); put(&SML, h->names[1], W - 98, 44, 0); put(&SML, M[h->gap[1] & 3], W - 5, 44, 2); put(&SML, "START - PAUSE", W - 98, 62, 0);
        for (int i = 0; i < NN; i += 3) map_dot((float)(i * 6), 0); return;
    }
    if (h->solo) {
        put(&SML, "SELECT - CAR", W - 98, 8, 0); for (int i = 0; i < 3; i++) { const int y = 24 + i * 18; if (i == h->me) for (int yy = y - 2; yy < y + 11; yy++) for (int xx = W - 100; xx < W - 98; xx++) dot(xx, yy, 0); put(&SML, h->names[i], W - 95, y, 0); put(&SML, h->gap[i] ? clock_s(h->gap[i]) : "-:--.--", W - 5, y + 8, 2); }
        for (int i = 0; i < NN; i += 3) map_dot((float)(i * 6), 0); return;
    }
    x = put(&BIG, num(h->place), W - 60, 4, 0); static const char *const ORD[4] = {"ST", "ND", "RD", "TH"}; put(&SML, ORD[h->place - 1], x + 2, 5, 0); put(&SML, "/", x + 3, 17, 0); put(&SML, num(h->cars), x + 9, 17, 0);
    if (!h->small) for (int i = 0; i < 4 && h->names[i]; i++) { int y = 34 + i * 11; if (i == h->me) for (int yy = y - 1; yy < y + 10; yy++) { const u32 m = yy & 1 ? 0xddddddddu : 0x77777777u; for (int xx = W - 100; xx < W - 4; xx += 32) { row32(xx, yy, ~0u, 1); row32(xx, yy, ~m, 0); } } put(&SML, num(i + 1), W - 98, y, 0); put(&SML, h->names[i], W - 5, y, 2); }
    if (!h->small) put(&SML, "GUTS", W - 98, 82, 0); for (int i = 0; i < NN; i += 3) map_dot((float)(i * 6), 0);
}
static void hud_prepare(const Hud *h) {
    const u32 key = (u32)(NN * 13 + NODE[9].z) * 5u + (u32)(h->solo + h->small * 4) * 77777u + (u32)(h->lap + h->place * 5 + h->me * 29 + h->best * 131) + (u32)(h->gap[0] + h->gap[1] * 4 + h->gap[2] * 16) * 7919u; if (key == over_key) return;
    over_key = key; const int wb = W >> 3, my = 72 - (H < 200 ? 6 : 0) + (H > 280 ? 20 : 0); over_[0] = (Over){.x = 0, .y = 2, .w = 12, .h = 53}; over_[1] = (Over){.x = (short)(wb - 13), .y = 2, .w = 13, .h = 94}; over_[2] = (Over){.x = 0, .y = (short)my, .w = 8, .h = 66};
    over_new(); hud_words(h); for (int o = 0; o < 3; o++) { Over *v = &over_[o]; for (int y = 0; y < v->h; y++) for (int x = 0; x < v->w; x++) { const int at = (v->y + y) * wb + v->x + x; v->ink[y][x] = fb[0][at]; v->white[y][x] = fb[1][at]; } } over_new();
}
static void wheel_bar(const Hud *h) {
    const int x = 10, y = H - 14, n = 56, at = x + n / 2 + (int)(h->wheel * (float)(n / 2 - 3)); for (int k = -2; k < 9; k++) for (int q = 0; q < 96; q += 32) row32(x - 4 + q, y + k, ~0u, 1);
    row32(x, y + 3, ~0u, 0); row32(x + 32, y + 3, ~0u << (64 - n), 0); for (int k = 0; k < 7; k++) { row32(x, y + k, 1u << 31, 0); row32(x + n / 2, y + k, 1u << 31, 0); row32(x + n - 1, y + k, 1u << 31, 0); row32(at - 2, y + k, 0xf8000000u, 0); }
    if (h->help > 0.25f) put(&SML, "HELP", x + n + 5, y - 2, 0);
}
static void hud_race(const Hud *h) {
    for (int o = 0; o < 3; o++) { const Over *v = &over_[o]; for (int y = 0; y < v->h; y++) { const int at = (v->y + y) * (W >> 3) + v->x; const u8 *i = v->ink[y], *w = v->white[y]; over_row(v->y + y); U4 for (int x = 0; x < v->w; x++) over8(at + x, i[x], w[x]); } }
    for (int i = 3; i >= 0; i--) map_dot(h->map[i], i ? 1 : 2);
    put(&SML, clock_s(h->cs), 88, 31, 2); if (!h->solo && !h->small) put(&SML, num(h->style), W - 5, 82, 2); wheel_bar(h);
    const int cx = W - 38, cy = H - 38; dial(&face[0], 31, clampf(h->rpm, 0, 1.02f), 0.64f, 0.70f, 2);
    put(&MID, h->gear ? num(h->gear) : "N", cx + 24, cy + 1, 1); put(&MID, num(h->kmh), W - 4, cy + 18, 2);
    dial(&face[1], 16, h->boost, 0.64f, 0.70f, 1);
    for (int i = 0; i < 12; i++) { int xx = cx - 72 + i * 4, on = (float)i < h->nitro * 12; for (int yy = H - 6; yy < H - 1; yy++) { const int q = xx - 1 + (H - yy) / 3; row32(q, yy, 0xf8000000u, 1); if (on && yy > H - 6 && yy < H - 2) row32(q + 1, yy, 0xe0000000u, 0); } }
    put(&SML, "N2O", cx - 90, H - 10, 1);
    if (h->note) put(&MID, h->note, W - 8, h->small ? 36 : 98, 2);
    if (h->big) { int big = 1; for (const char *p = h->big; *p; p++) big &= glyph(&BIG, *p) >= 0; put(big ? &BIG : &MID, h->big, W / 2, 70, 1); }
}
static void hud_drag(const Hud *h) {
    const float cx = 176, cy = (float)H * 0.5f + 2, r = 164; const int n = 32; float a0 = 0.5f + 0.112f, span = 0.224f;
    for (int i = 0; i <= n; i++) { float t = (float)i / n, a = a0 - span * t, c = fcos(a), s = -fsin(a); int mj = i % 4 == 0; float l = mj ? r - 13 : r - 6; if (t >= 0.80f) seg(cx + c * (r + 3), cy + s * (r + 3), cx + c * (r - 4), cy + s * (r - 4), 5, 0); seg(cx + c * r, cy + s * r, cx + c * l, cy + s * l, mj ? 4 : 3, 1); seg(cx + c * r, cy + s * r, cx + c * l, cy + s * l, mj ? 2 : 1, 0); if (mj) put(&SML, num(i / 4), (int)(cx + c * (r - 21)), (int)(cy + s * (r - 21)) - 5, 1); }
    for (int i = 0; i < 80; i++) { float a = a0 - span * (float)i / 80, b = a0 - span * (float)(i + 1) / 80, rr = r + 5; seg(cx + fcos(a) * rr, cy - fsin(a) * rr, cx + fcos(b) * rr, cy - fsin(b) * rr, i >= 64 ? 5 : 1, 0); }
    float a = a0 - span * h->rpm, c = fcos(a), s = -fsin(a); seg(cx + c * (r + 6), cy + s * (r + 6), cx + c * (r - 34), cy + s * (r - 34), 8, 1); seg(cx + c * (r + 5), cy + s * (r + 5), cx + c * (r - 33), cy + s * (r - 33), 4, 0);
    put(&BIG, h->gear ? num(h->gear) : "N", 78, 8, 1);
    int x = put(&BIG, num(h->place), W - 60, 4, 0); static const char *const ORD[4] = {"ST", "ND", "RD", "TH"}; put(&SML, ORD[h->place - 1], x + 2, 5, 0); put(&SML, "/", x + 3, 17, 0); put(&SML, num(h->cars), x + 9, 17, 0);
    put(&MID, num(h->kmh), W - 40, 44, 2); put(&SML, "KM/H", W - 37, 50, 0); put(&SML, clock_s(h->cs), W - 6, 33, 2);
    dial(&face[1], 17, h->boost, 0.64f, 0.70f, 1); put(&SML, "TURBO", W - 26, H - 11, 1);
    if (h->big) put(&BIG, h->big, W / 2, 62, 1);
    if (h->note) put(&MID, h->note, W / 2, 62, 1);
}
static void hud_new(int drag) { if (drag) face_new(&face[1], W - 26, H - 20, 17, 8, 0.75f); else { face_new(&face[0], W - 38, H - 38, 31, 18, 0.80f); face_new(&face[1], W - 91, H - 25, 16, 8, 0.75f); } }
