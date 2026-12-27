#define NTEX_AT 1000
#include "town_art.h"
#include "town_map.h"
/* The city is a separate data cart. The game reads all city data before a race and nothing during a race. */
static House HOUSE[MAX_HOUSE]; static Prop PROP[MAX_PROP]; static Thing THING[MAX_THING]; static short PIECE[MAX_PIECE][5], JUNCTION[MAX_JUNC][2]; static int nhouse, nprop, nthing, npiece, njunc;
enum { NVIS = 16000, NSPIN = 26000 }; static u16 VIS[NVIS], SPIN[NSPIN], VIS_AT[MAXN / 4 + 2], SPIN_AT[MAXN / 4 + 2];     /* Visible items for every 24 m. VIS: looking along the way. SPIN: looking in any direction, for a car that has spun. */
enum { D_HOUSE, D_PROP, D_THING, D_PIECE, D_JUNC, D_SITE, D_SEE, D_WAY, D_NODE = 0, D_LINE, D_VIS, D_AT, D_VIS_BACK, D_AT_BACK, D_SPIN, D_SPIN_AT, D_PER_WAY };
#ifndef GAME_NAME
#define GAME_NAME "Night Shift"
#endif
#define CITY_CART GAME_NAME ": City"
static int city_part(int k, void *to, int size) {
    u32 h[2], e[2]; if (data_read(CITY_CART, 0, h, 8) != 8 || h[0] != 0x59544943u || (h[1] & 0xffff) != 2) return -1; if (k >= (int)(h[1] >> 16)) return 0;
    if (data_read(CITY_CART, 8 + k * 8, e, 8) != 8 || e[1] > (u32)size) return -1; return e[1] == 0 ? 0 : data_read(CITY_CART, (int)e[0], to, (int)e[1]) == (int)e[1] ? (int)e[1] : -1;
}
/* Title shot places. x, z: middle of a street in 1/10 m. s, c: direction in 1/1000. Visible items: n numbers from at, read at each cut. */
typedef struct { short x, z, s, c, kind, side, mark, n; int at; } Site; enum { NSITE = 90, NSEE = 1500 }; static Site SITE[NSITE]; static int nsite, nsee; static u16 SEE[NSEE];
static void see_read(const Site *q) { u32 e[2]; nsee = 0; if (data_read(CITY_CART, 8 + D_SEE * 8, e, 8) == 8 && data_read(CITY_CART, (int)e[0] + q->at * 2, SEE, q->n * 2) == q->n * 2) nsee = q->n; }
static int city_open(void) {
    nhouse = city_part(D_HOUSE, HOUSE, sizeof HOUSE) / (int)sizeof(House); nprop = city_part(D_PROP, PROP, sizeof PROP) / (int)sizeof(Prop); nthing = city_part(D_THING, THING, sizeof THING) / (int)sizeof(Thing); npiece = city_part(D_PIECE, PIECE, sizeof PIECE) / 10; njunc = city_part(D_JUNC, JUNCTION, sizeof JUNCTION) / 4;
    nsite = city_part(D_SITE, SITE, sizeof SITE) / (int)sizeof(Site); return nsite >= 0 && nhouse > 0 && nprop > 0 && nthing > 0 && npiece > 0 && njunc > 0;
}
static int city_way(int w, int back, int part) {
    const int k = D_WAY + w * D_PER_WAY;
    if (!part) { const int n = city_part(k + D_NODE, way_node, sizeof way_node) / (int)sizeof(Node); if (n < 8 || city_part(k + D_LINE, way_line, sizeof way_line) != n * 2) return 0; WAYS[w].nn = (short)n; return 1; }
    return (part == 1 ? city_part(k + (back ? D_VIS_BACK : D_VIS), VIS, sizeof VIS) : part == 2 ? city_part(k + (back ? D_AT_BACK : D_AT), VIS_AT, sizeof VIS_AT) : part == 3 ? city_part(k + D_SPIN, SPIN, sizeof SPIN) : city_part(k + D_SPIN_AT, SPIN_AT, sizeof SPIN_AT)) >= 0;
}
static Tex utex[NUTEX - NTEX_AT];
#define U(n) (&utex[(n) - NTEX_AT])

INL float smooth(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
static float ground(float x, float z) { float y = 12 * smooth((z - 545) / 125); if (fabs1(x - 1000) < 13 && z > -40 && z < 400) y += 9 * smooth((z + 30) / 130) * smooth((390 - z) / 130); return y; }
static V3 spot(float x, float z, float h) { V3 p; h += ground(x, z); x -= cam.x; z -= cam.z; p.x = x * cam.c - z * cam.s; p.z = x * cam.s + z * cam.c; p.y = h - cam.y; return p; }
static void side_(float x0, float z0, float x1, float z1, float y0, float y1, const Tex *t, float u0, float u1, float v0, float v1, int fl) { const V3 a = spot(x0, z0, 0), b = spot(x1, z1, 0); wall(a.x, a.z, b.x, b.z, a.y + y0, b.y + y0, a.y + y1, b.y + y1, t, u0, u1, v0, v1, fl); }
static void level_(float x0, float z0, float x1, float z1, float y, float y0, float y1, const Tex *t, float u0, float u1, float v0, float v1, int fl) { const V3 a = spot(x0, z0, 0), b = spot(x1, z1, 0); y -= cam.y; wall(a.x, a.z, b.x, b.z, y + y0, y + y0, y + y1, y + y1, t, u0, u1, v0, v1, fl); }
static const Tex *front_of(int f) { return f < NTEX_AT ? &tex[f] : &utex[f - NTEX_AT]; }
static int tick, way_no, way_back; static u32 blink;
static float noise2(float x, float y, int wrap) { const int i = flo(x), j = flo(y); const float a = x - (float)i, b = y - (float)j;
#define NZ(i, j) ((float)(hash((u32)((j) * 57 + (i) % wrap) + 9000u) & 255) / 255)
    return (NZ(i, j) * (1 - a) + NZ(i + 1, j) * a) * (1 - b) + (NZ(i, j + 1) * (1 - a) + NZ(i + 1, j + 1) * a) * b; }
enum { CLW = 640, CLH = 100 }; static u8 cloud[CLH * (CLW + 4)];
static void cloud_new(void) { for (int y = 0; y < CLH; y++) for (int x = 0; x < CLW + 4; x++) { const float a = (float)(x % CLW) / CLW, e = (float)y / 100, up = clampf(1 - e * 1.1f, 0, 1), c = noise2(a * 38, e * 13, 38) * 0.6f + noise2(a * 95, e * 28 + 60, 95) * 0.4f; cloud[y * (CLW + 4) + x] = (u8)clampf(up * (0.30f + c * 1.05f) * 100, 0, 127); } }
static Tex dry, mid;
static void dry_new(void) {
    static u8 a[64 * 64 * 4 / 3 + 64], b[256 * 64 * 4 / 3 + 512]; int n = 0; dry = tex[G_WALK]; mid = tex[R_MAIN]; for (int m = 0; m < dry.n; m++) { const u8 *p = tex[G_WALK].m[m]; dry.m[m] = a + n; for (int k = (dry.w >> m) * (dry.h >> m); k > 0; k--, p++) a[n++] = (u8)((*p & 127) >> 1); }
    n = 0; for (int m = 0; m < mid.n; m++) { const u8 *p = tex[R_MAIN].m[m]; mid.m[m] = b + n; for (int k = (mid.w >> m) * (mid.h >> m); k > 0; k--, p++) b[n++] = (u8)((*p & 127) > 52 ? 44 : *p); }
}
static void town_load(void) {
    if (utex[0].n) return; cloud_new();
    for (int i = 0; i < LEN(utex); i++) { tex_load(&utex[i], UART[i].b, UART[i].w, UART[i].h, UART[i].key); tex_turn(&utex[i]); }
    for (int t = R_MAIN; t <= R_CROSS; t++) for (int m = 0; m < tex[t].n; m++) { u8 *p = (u8 *)(__UINTPTR_TYPE__)tex[t].m[m]; for (int k = (tex[t].w >> m) * (tex[t].h >> m); k > 0; k--, p++) *p = (u8)(128 | (*p & 127) * 10 >> 4); }
    for (int m = 0; m < tex[G_WALK].n; m++) { u8 *p = (u8 *)(__UINTPTR_TYPE__)tex[G_WALK].m[m]; for (int k = (tex[G_WALK].w >> m) * (tex[G_WALK].h >> m); k > 0; k--, p++) *p = (u8)(128 | (*p & 127) * 7 >> 4); }
    dry_new();
}
static void town_sky(void) {
    const float tx = 60 - cam.x, tz = 900 - cam.z, n = 1 / root(tx * tx + tz * tz + 1), gx = (tx * cam.c - tz * cam.s) * n, gz = (tx * cam.s + tz * cam.c) * n, head = angle_of(cam.s, cam.c); static u8 lit[FWW]; static short at[FWW]; const int w = W >> 2, base = imin(H, flo(HZN));
    for (int x = 0; x < w; x++) { const float a = ((float)(x * 4 + 2) - CXF) / FOC, near = clampf((gx * a + gz) * rcp(root(1 + a * a)), 0, 1); lit[x] = (u8)(20 + near * near * near * 62); int u = (int)((head + a * (1 - a * a * 0.28f)) * (CLW * 0.159155f)); u %= CLW; at[x] = (short)(u < 0 ? u + CLW : u); }
    const int k = (int)(100 / FOC * 256); for (int y = 0; y < base; y++) { const u8 *T = cloud + imin(CLH - 1, (base - 1 - y) * k >> 8) * (CLW + 4); u32 *d = Gw + y * FWW; for (int x = 0; x < w; x++) d[x] = (u32)(T[at[x]] * lit[x] >> 7) * 0x01010101u; }
    for (int y = imax(0, base); y < H; y++) fill4(Gw + y * FWW, 0x89898989u, w);
}
static float CARX[16], CARZ[16];
static void pool(V3 p, float r, int amp) {
    if (p.z < -r) return; const float far_ = p.z + r, near_ = fmax1(1, p.z - r); const int ya = imax(flo(HZN) + 1, flo(HZN - p.y * FOC * rcp(far_))), yb = imin(H, flo(HZN - p.y * FOC * rcp(near_)) + 1);
    for (int y = ya; y < yb; y++) {
        const float z = -p.y * FOC * rcp((float)y + 0.5f - HZN), k = FOC * rcp(z), rx = r * k, cx = CXF + p.x * k; const int v = (int)((z - p.z + r) * 16 / r); if ((u32)v > 31) continue;
        const int a = imax(0, flo(cx - rx)) >> 2, e = (imin(W, flo(cx + rx) + 1) + 3) >> 2; if (a >= e) continue; const u8 *T = blob + v * 32; const float kx = 16 * rcp(rx); const int dU = (int)(kx * 4 * 65536); int U = (int)(((float)(a * 4 + 2) - cx + rx) * kx * 65536); u32 *d = Gw + y * FWW + a;
        U4 for (int n = e - a; n > 0; n--, d++, U += dU) if ((u32)U < 32u << 16) { const u32 g = (u32)(T[U >> 16] * amp) >> 6; const u32 w = *d, h = shot.on ? HI1 : w & HI1; *d = add4(w & LO7, imin((int)g, 127) * 0x01010101u & (h >> 7) * 127) | h; }
    }
}
static void light_at(V3 p, float size, int amp) { if (p.z > 1) lamp(p, size, p.z > 90 ? amp * 90 / (int)p.z : amp); }
static void rope(V3 a, V3 m, V3 b, float w, int v) { if (a.z < 1 || b.z < 1 || m.z < 1) return; const float f = FOC / a.z, g = FOC / m.z, h = FOC / b.z; bar(CXF + a.x * f, HZN - a.y * f, CXF + m.x * g, HZN - m.y * g, w, v); bar(CXF + m.x * g, HZN - m.y * g, CXF + b.x * h, HZN - b.y * h, w, v); }
static void thing_draw(int i) {
    const Thing *t = &THING[i]; const float tx = t->x * 0.1f, tz = t->z * 0.1f, s = t->s * 0.001f, c = t->c * 0.001f, a = t->a * 0.1f; const V3 p = spot(tx, tz, 0); if (p.z < 1) return;
    const int flip = (tx - cam.x) * c - (tz - cam.z) * s > 0;
#define PLATE(l, from, y0, y1, T, w, h) side_(tx + s * (from), tz + c * (from), tx + s * ((from) + (l)), tz + c * ((from) + (l)), y0, y1, T, flip ? w : 0, flip ? 0 : w, 0, h, KEY)
    switch (t->what) {
    case G_BARR: PLATE(a * 2, -a, 0, 1.25f, U(U_BARR), a * 50, 31.9f); for (int e = -1; e < 2; e += 2) light_at(spot(tx + s * (float)e * a * 0.8f, tz + c * (float)e * a * 0.8f, 1.15f), 0.10f, (blink >> 3 ^ (u32)(e > 0)) & 1 ? 190 : 40); break;
    case G_LORRY: PLATE(10.6f, -5.3f, 0, 4, U(U_LORRY), 127.9f, 63.9f); break;
    case G_STOP: PLATE(4, -2, 0, 2.7f, U(U_STOP), 63.9f, 63.9f); break;
    case G_WASH: PLATE(20, -10, 7.4f, 10.4f, U(U_WASH), 255, 31.9f); break;
    case G_SKIP: side_(tx - s * 2, tz - c * 2, tx + s * 2, tz + c * 2, 0, 1.5f, &tex[W_RAIL], 0, 40, 0, 15.9f, 0); break;
    case G_PHONE: board3(U(U_PHONE), p.x, p.y, p.z, 1.0f, 2.3f); break;
    case G_TREE: board3(&tex[P_DARK], p.x, p.y, p.z, a * 0.86f, a); break;
    case G_LANTERN: { const float k = FOC / p.z; bar(CXF + p.x * k, HZN - (p.y + 3.2f) * k, CXF + p.x * k, HZN - p.y * k, 0.1f * k, 60); light_at(spot(tx, tz, 3.4f), 0.2f, 120); break; }
    case G_STEAM: for (int q = 0; q < 6; q++) { const float h = 0.4f + (float)q * 0.75f, k = FOC / p.z, r = (0.5f + (float)q * 0.32f) * k; halo(CXF + (p.x + 0.35f * fsin((float)q * 0.21f + (float)(blink & 63) / 64)) * k, HZN - (p.y + h) * k, r, r, 62 - q * 9); } break;
    case G_WIRE: for (int q = 0; q < 3; q++) { const float o = (float)q * 0.6f, y = 8 + o * 0.6f; rope(spot(tx - s * 10 + c * o, tz - c * 10 - s * o, y), spot(tx + c * (o - 1), tz - s * (o - 1), y - 0.9f), spot(tx + s * 10 + c * (o * 2 - 3), tz + c * 10 - s * (o * 2 - 3), 8.3f), 1, 46); } break;
    case G_SIGN: board3(&tex[t->a], p.x, p.y + 5, p.z, t->b * 0.036f, t->b * 0.1f); break;
    case G_ORIENT: PLATE(24, -0.5f, 14.5f, 24, U(U_ORIENT), 127.9f, 63.9f); break;
    case G_ARROWS: {
        if ((t->b > 0) != way_back) break; const int right = (a > 0) != flip; for (int e = -1; e < 2; e += 2) { const V3 q = spot(tx + s * 8 * (float)e, tz + c * 8 * (float)e, 0); if (q.z < 1) continue; const float k = FOC / q.z; bar(CXF + q.x * k, HZN - (q.y + 7.6f) * k, CXF + q.x * k, HZN - q.y * k, 0.3f * k, 40); }
        side_(tx - s * 14, tz - c * 14, tx + s * 14, tz + c * 14, 6.2f, 18, &tex[G_DARK], 0, 20, 0, 9, 0);
        side_(tx - s * 10.4f, tz - c * 10.4f, tx + s * 10.4f, tz + c * 10.4f, 7.4f, 16.4f, &tex[W_RAIL], 0, 1, 0, 1, 0); side_(tx - s * 10.1f, tz - c * 10.1f, tx + s * 10.1f, tz + c * 10.1f, 7.8f, 16.0f, &tex[G_DARK], 0, 20, 0, 9, 0);
        side_(tx - s * 9.4f, tz - c * 9.4f, tx + s * 9.4f, tz + c * 9.4f, 8.2f, 15.6f, &tex[N_CHEV3], right ? 0 : 127.9f, right ? 127.9f : 0, 0, 31.9f, KEY); break; }
    case G_OBELISK: { const float k = FOC / p.z; bar(CXF + p.x * k, HZN - (p.y + 22) * k, CXF + p.x * k, HZN - p.y * k, 1.7f * k, 96); bar(CXF + (p.x - 0.8f) * k, HZN - (p.y + 21) * k, CXF + (p.x - 0.8f) * k, HZN - p.y * k, 0.5f * k, 30); halo(CXF + p.x * k, HZN - (p.y + 5) * k, 6 * k, 8 * k, 90); break; }
    case G_FOUNT: { const float k = FOC / p.z; for (int q = -2; q < 3; q++) bar(CXF + (p.x + (float)q * 0.2f) * k, HZN - (p.y + 4.5f - fabs1((float)q)) * k, CXF + (p.x + (float)q * 1.4f) * k, HZN - (p.y + 0.8f) * k, 0.12f * k, 110); bar(CXF + (p.x - 5) * k, HZN - (p.y + 0.5f) * k, CXF + (p.x + 5) * k, HZN - (p.y + 0.5f) * k, 0.8f * k, 88); halo(CXF + p.x * k, HZN - (p.y + 2) * k, 6 * k, 4 * k, 110); break; }
    case G_PYLON: for (int e = -1; e < 2; e += 2) {
        const float x = tx + (float)e * 10.2f; const V3 a = spot(x, tz, 0); const float k = FOC / a.z; bar(CXF + a.x * k, HZN - (a.y + 44) * k, CXF + a.x * k, HZN - (a.y - (fabs1(cam.x - 1000) < 13 ? 0 : 12)) * k, fmax1(1, 1.5f * k), 104); light_at(spot(x, tz, 45), 0.4f, 170);
        for (int q = -6; q < 7; q++) { const float zz = tz + (float)q * 11; if (!q || p.z > 260 || (p.z > 90 && q % 3)) continue; const V3 b = spot(tx + (float)e * 9.2f, zz, 1.2f), c = spot(x, tz, 43 - fabs1((float)q)); if (b.z > 1.2f) bar(CXF + c.x * FOC / c.z, HZN - c.y * FOC / c.z, CXF + b.x * FOC / b.z, HZN - b.y * FOC / b.z, 1, 92); }
        } for (int q = 0; q < 2; q++) { const V3 a = spot(tx - 10.2f, tz, 20 + (float)q * 20), b = spot(tx + 10.2f, tz, 20 + (float)q * 20); const float k = FOC / a.z, m = FOC / b.z; bar(CXF + a.x * k, HZN - a.y * k, CXF + b.x * m, HZN - b.y * m, fmax1(1, 1.3f * k), 96); } break;
    case G_OPEN: { PLATE(14, -7, 0.1f, 6.6f, U(U_OPEN), 63.9f, 31.9f); const float k = FOC / p.z; halo(CXF + p.x * k, HZN - p.y * k, 12 * k, 2.4f * k, 150); break; }
    case G_CRANE: { const float k = FOC / p.z; for (int e = -1; e < 2; e += 2) bar(CXF + (p.x + (float)e * 8) * k, HZN - p.y * k, CXF + (p.x + (float)e * 5) * k, HZN - (p.y + 40) * k, fmax1(1, 1.1f * k), 74); bar(CXF + (p.x - 34) * k, HZN - (p.y + 42) * k, CXF + (p.x + 16) * k, HZN - (p.y + 40) * k, fmax1(1, 1.4f * k), 82); bar(CXF + p.x * k, HZN - (p.y + 58) * k, CXF + (p.x - 34) * k, HZN - (p.y + 43) * k, 1, 66); light_at(spot(tx, tz, 58), 0.4f, 180); { const float x = CXF + (p.x - 20) * k, y = HZN - (p.y + 41) * k; halo(x, y, fmax1(5, 9 * k), fmax1(5, 9 * k), 255); halo(x, y + 20 * k, 7 * k, 24 * k, 90); } break; }
    case G_SHIP: side_(tx - 55, tz, tx + 55, tz, -4, 9, &tex[G_DARK], 0, 60, 0, 30, 0); side_(tx + 28, tz, tx + 50, tz, 9, 26, U(U_TOWER), 0, 63.9f, 0, 60, 0); for (int e = -2; e < 3; e++) light_at(spot(tx + (float)e * 24, tz, 11), 0.3f, 130); break;
    }
}
#define NEAR_FRONT 55
/* Side 0 is the front. The other sides follow to the right around the house. */
static void corner(const House *q, int k, float *x, float *z) { const float s = q->s * 0.0001f, c = q->c * 0.0001f, w = k == 1 || k == 2 ? q->w * 0.1f : 0, d = k > 1 ? q->d * 0.1f : 0; *x = q->x * 0.1f + s * w - c * d; *z = q->z * 0.1f + c * w + s * d; }
static float rim(float d) { return shot.on && d < 240 ? fmax1(0.3f, d * 0.010f) : 0; }
static void house_draw(int i, int side, float d) {
    const House *q = &HOUSE[i]; const float hb = 4.8f, h = q->h * 0.1f, u = q->u; float ax, az, bx, bz, fx, fz; corner(q, side, &ax, &az); corner(q, side + 1 & 3, &bx, &bz); corner(q, 0, &fx, &fz); const float y = ground(fx, fz);
    if ((bx - ax) * (cam.z - az) - (bz - az) * (cam.x - ax) >= 0) { if (cam.y > y + h) { const float r = rim(d); level_(ax, az, bx, bz, y, 0, h - r, &tex[G_DARK], 0, 20, 0, 20, 0); if (r > 0) level_(ax, az, bx, bz, y, h - r, h, &tex[W_RAIL], 0, 1, 0, 1, 0); } return; }
    const float w = (side & 1 ? q->d : q->w) * 0.1f; const int shop = q->base != U_SHUT && q->base != U_WARE;
    if (d < 110 || (shop && d < 220)) level_(ax, az, bx, bz, y, y > 0.1f && y < 11.9f ? -1.5f : 0, hb, front_of(q->base), u * 2, u * 2 + w * 10, 0, 63.9f, 0); else { const float r = cam.y > y + h ? rim(d) : 0; level_(ax, az, bx, bz, y, -1, h - r, U(U_FAR), u, u + w * 5, 0, h * 5, 0); if (r > 0) level_(ax, az, bx, bz, y, h - r, h, &tex[W_RAIL], 0, 1, 0, 1, 0); return; }
    if (d < NEAR_FRONT) level_(ax, az, bx, bz, y, hb, h, front_of(q->front), u, u + w * 5, 0, (h - hb) * 5, 0); else { level_(ax, az, bx, bz, y, h - 0.35f, h, &tex[W_RAIL], 0, 1, 0, 1, 0); level_(ax, az, bx, bz, y, hb, h - 0.35f, U(U_FAR), u, u + w * 5, 0, (h - hb) * 5, 0); }
}
static void prop_draw(int i) {
    const float x = PROP[i].x * 0.1f, z = PROP[i].z * 0.1f, s = PROP[i].s * 0.01f, c = PROP[i].c * 0.01f; const V3 p = spot(x, z, 0); if (p.z < 1.2f) return;
    if (PROP[i].kind == K_LAMP) { const V3 a = spot(x, z, 7.4f), b = spot(x + s * 2.4f, z + c * 2.4f, 7.7f); const float k = FOC / p.z, w = 0.13f * k; if (b.z < 1) return; bar(CXF + p.x * k, HZN - a.y * k, CXF + p.x * k, HZN - p.y * k, w, 50); bar(CXF + a.x * k, HZN - a.y * k, CXF + b.x * FOC / b.z, HZN - b.y * FOC / b.z, w * 0.7f, 50); { const float q = FOC / b.z; halo(CXF + b.x * q, HZN - (b.y - 2.5f) * q, 8.5f * q, 7 * q, b.z > 60 ? 58 * 60 / (int)b.z : 58); } light_at(b, 0.17f, 120); }
    else if (p.z < 160) { wheels = (Wheels){0}; car_draw(TAXI, p.x, p.y, p.z, angle_of(s * cam.c - c * cam.s, s * cam.s + c * cam.c) * 0.159155f, 0, 0, -62); }
}
static void tower(void) {
    const float x = 0, z = 985; static const float H_[4] = {186, 140, 92, 0}; for (int k = 2; k >= 0; k--) { const float r = 15 + (float)k * 7, top = H_[k], low = k == 2 ? 0 : H_[k + 1]; if (cam.z < z - r) side_(x - r, z - r, x + r, z - r, low, top, U(U_TOWER), 0, 63.9f, 0, (top - low) * 2.2f, 0); if (cam.x > x + r) side_(x + r, z - r, x + r, z + r, low, top, U(U_TOWER), 0, 63.9f, 0, (top - low) * 2.2f, 0); if (cam.x < x - r) side_(x - r, z + r, x - r, z - r, low, top, U(U_TOWER), 0, 63.9f, 0, (top - low) * 2.2f, 0); }
    for (int k = 0; k < 7; k++) { const float a = (float)k / 7, r = 15; const V3 p = spot(x + r * 1.4f * fcos(a), z + r * 1.4f * fsin(a), 186), q = spot(x + r * 0.3f * fcos(a), z + r * 0.3f * fsin(a), 212 + (float)(k * 5 % 7) * 1.5f); if (p.z > 1) bar(CXF + p.x * FOC / p.z, HZN - p.y * FOC / p.z, CXF + q.x * FOC / q.z, HZN - q.y * FOC / q.z, 9 * FOC / p.z * 0.35f, 118); }
    light_at(spot(x, z, 222), 0.9f, 190); const V3 g = spot(x, z, 196); if (g.z > 1) halo(CXF + g.x * FOC / g.z, HZN - g.y * FOC / g.z, 48 * FOC / g.z, 36 * FOC / g.z, 90);
}
static void wheel(void) {
    const float x = 660, z = 330, r = 42, y = 48; float ox = 0, oy = 0; for (int k = 0; k <= 32; k++) {
        const float a = (float)k / 32; const V3 p = spot(x + 3, z + r * fcos(a), y + r * fsin(a)); if (p.z < 2) return; const float f = FOC / p.z, sx = CXF + p.x * f, sy = HZN - p.y * f; if (k) bar(ox, oy, sx, sy, 1, 86); ox = sx; oy = sy;
        const V3 c = spot(x + 3, z, y); if (k % 4 == 0) bar(CXF + c.x * FOC / c.z, HZN - c.y * FOC / c.z, sx, sy, 1, 40); if (k % 2 == 0 && k != 10 && k != 26) { halo(sx, sy, fmax1(2.4f, f * 1.6f), fmax1(2.4f, f * 1.6f), 190); bar(sx, sy, sx + 0.5f, sy, fmax1(1, f * 0.7f), 127); }
    }
    for (int e = -1; e < 2; e += 2) { const V3 a = spot(x + 3, z + (float)e * 18, 0), c = spot(x + 3, z, y); bar(CXF + a.x * FOC / a.z, HZN - a.y * FOC / a.z, CXF + c.x * FOC / c.z, HZN - c.y * FOC / c.z, 1.2f, 70); }
}
static void chimney(void) {
    const float x = 660, z = -900; const V3 p = spot(x, z, 0); if (p.z < 5) return; const float f = FOC / p.z; bar(CXF + p.x * f, HZN - (p.y + 92) * f, CXF + p.x * f, HZN - p.y * f, fmax1(1, 6 * f), 40); for (int k = 1; k < 4; k++) light_at(spot(x, z, (float)k * 28), 0.35f, 110);
    halo(CXF + p.x * f, HZN - (p.y + 99) * f, 46 * f, 34 * f, 150); halo(CXF + (p.x + 3) * f, HZN - (p.y + 98) * f, 11 * f, 17 * f, 255); halo(CXF + p.x * f, HZN - (p.y + 95) * f, 8 * f, 11 * f, 255); bar(CXF + (p.x + 34) * f, HZN - (p.y + 74) * f, CXF + (p.x + 34) * f, HZN - p.y * f, fmax1(1, 6 * f), 46); bar(CXF + (p.x - 2.6f) * f, HZN - (p.y + 92) * f, CXF + (p.x - 2.6f) * f, HZN - p.y * f, 1, 96);
}
enum { KEPT = 9000 };
enum { V_PROP = MAX_HOUSE * 4, V_THING = V_PROP + MAX_PROP, V_LIGHT = V_THING + MAX_THING, V_POOL = V_LIGHT + MAX_JUNC * 4, V_PIECE = V_POOL + MAX_PROP, V_MARK = V_PIECE + MAX_PIECE, V_END = V_MARK + 3 };
enum { V_RAIL = V_END + NCAR, V_POST = V_RAIL + MAXN };
typedef struct { float d; u16 id; short l, r, at; } Item; static Item item[720]; static int nitem; static short clip_[FW + 2], kept[KEPT]; static int nkept;
#define ITEM item
static int away(int id) { float ax, az, bx, bz; corner(&HOUSE[id >> 2], id & 3, &ax, &az); corner(&HOUSE[id >> 2], (id & 3) + 1 & 3, &bx, &bz); return (bx - ax) * (cam.z - az) - (bz - az) * (cam.x - ax) >= 0; }
static float where(int id, float *x, float *z) {
    if (id < V_PROP) { const House *q = &HOUSE[id >> 2]; const float s = q->s * 0.0001f, c = q->c * 0.0001f, w = q->w * 0.1f, d = q->d * 0.1f, ex = cam.x - q->x * 0.1f, ez = cam.z - q->z * 0.1f, t = ex * s + ez * c, o = ez * s - ex * c, dx = fmax1(0, fmax1(-t, t - w)), dz = fmax1(0, fmax1(-o, o - d)); corner(q, 2, x, z); *x = (*x + q->x * 0.1f) * 0.5f; *z = (*z + q->z * 0.1f) * 0.5f; return root(dx * dx + dz * dz); }
    if (id < V_THING) { *x = PROP[id - V_PROP].x * 0.1f; *z = PROP[id - V_PROP].z * 0.1f; } else if (id < V_LIGHT) { *x = THING[id - V_THING].x * 0.1f; *z = THING[id - V_THING].z * 0.1f; }
    else if (id < V_POOL) { const int k = id - V_LIGHT; *x = JUNCTION[k >> 2][0] * 0.1f + (k & 1 ? 9.4f : -9.4f); *z = JUNCTION[k >> 2][1] * 0.1f + (k & 2 ? 9.4f : -9.4f); }
    else if (id < V_PIECE) { *x = PROP[id - V_POOL].x * 0.1f + PROP[id - V_POOL].s * 0.03f; *z = PROP[id - V_POOL].z * 0.1f + PROP[id - V_POOL].c * 0.03f; } else { const short *p = PIECE[id - V_PIECE]; *x = (p[0] + p[2]) * 0.05f; *z = (p[1] + p[3]) * 0.05f; }
    const float dx = *x - cam.x, dz = *z - cam.z; return root(dx * dx + dz * dz);
}
static void ground_draw(int id) {
    if (id < V_PIECE) { const V3 p = spot(PROP[id - V_POOL].x * 0.1f + PROP[id - V_POOL].s * 0.03f, PROP[id - V_POOL].z * 0.1f + PROP[id - V_POOL].c * 0.03f, 0); const int amp = shot.on ? 27 : 38; pool(p, 11, p.z > 40 ? amp * 40 / (int)p.z : amp); return; }
    const short *p = PIECE[id - V_PIECE]; const float x0 = p[0] * 0.1f, z0 = p[1] * 0.1f, x1 = p[2] * 0.1f, z1 = p[3] * 0.1f, w = p[4] * 0.1f;
    const float L = root((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0)), ux = (x1 - x0) / L, uz = (z1 - z0) / L; static const float O[4] = {-3.4f, 0, 0, 3.4f};
    for (int k = 0; k < 3; k++) { const float a = (k ? k == 2 ? w : -w : -w) + (k == 0 ? O[0] : 0), b = k == 0 ? -w : k == 1 ? w : w + 3.4f; const V3 e = spot(x0 + uz * a, z0 - ux * a, 0), f = spot(x0 + uz * b, z0 - ux * b, 0), g = spot(x1 + uz * b, z1 - ux * b, 0), h = spot(x1 + uz * a, z1 - ux * a, 0); const float u = k == 1 ? 255.9f : 14, v = L * 4; const P3 q[4] = {{e.x, e.y, e.z, 0, 0}, {f.x, f.y, f.z, u, 0}, {g.x, g.y, g.z, u, v}, {h.x, h.y, h.z, 0, v}}; flat_poly(q, 4, k == 1 ? &tex[R_MAIN] : shot.on ? &tex[G_WALK] : &dry, WET); }
}
static void water(void) { static const float Q[4][4] = {{1012, 20, 1400, 520}, {810, 40, 990, 325}, {985, 60, 1015, 320}, {1400, 20, 1700, 520}}; for (int k = 0; k < 4; k++) { const float y = -6, *q = Q[k]; P3 v[4]; for (int e = 0; e < 4; e++) { const float x = e == 1 || e == 2 ? q[2] : q[0], z = e > 1 ? q[3] : q[1]; V3 p = spot(x, z, 0); p.y = y - cam.y; v[e] = (P3){p.x, p.y, p.z, (x - q[0]) * 2, (z - q[1]) * 2}; } flat_poly(v, 4, &tex[G_DARK], WET); } }
static void shore(void) {
    static const short A[5][5] = {{838, 335, 986, 335, 6}, {1035, 526, 1396, 526, 7}, {1420, 500, 1420, 40, 6}, {1390, 14, 1030, 14, 7}, {970, 24, 838, 24, 5}}; const float w = (float)W;
    for (int q = 0; q < 5; q++) for (int i = 0; i < A[q][4]; i++) { const u32 h = hash((u32)(q * 16 + i)); const float t = ((float)i + 0.2f + (float)(h & 63) / 100) / (float)A[q][4], x = A[q][0] + (float)(A[q][2] - A[q][0]) * t, z = A[q][1] + (float)(A[q][3] - A[q][1]) * t, y = 5 + (float)(h >> 8 & 15); const V3 p = spot(x, z, 0); if (p.z < 20) continue; const float f = FOC / p.z, sx = CXF + p.x * f; if (sx < 0 || sx >= w) continue; bar(sx, HZN - (y - cam.y) * f - 1, sx, HZN - (y - cam.y) * f, 1, 127); streak(sx, HZN + (cam.y + 6) * f + 1, (float)H * (h & 64 ? 0.20f : 0.11f), 1, h & 128 ? 120 : 80); }
    if (cam.x > 960) return; float ox = 0, oy = 0; int had = 0; for (int z = -30; z <= 400; z += 43) { const V3 p = spot(991, (float)z, 0); if (p.z < 8) { had = 0; continue; } const float f = FOC / p.z, sx = CXF + p.x * f, sy = HZN - p.y * f; if (had) bar(ox, oy, sx, sy, 1, 74); bar(sx, sy - 7 * f, sx, sy - 6 * f, 1, 127); if (z > 30 && z < 330) streak(sx, sy + 14 * f, (float)H * 0.12f, 1, 90); ox = sx; oy = sy; had = 1; }
}
static void square(void) { P3 v[8]; for (int e = 0; e < 8; e++) { const float a = ((float)e + 0.5f) / 8, x = 50 * fcos(a), z = 50 * fsin(a); const V3 p = spot(x, 700 + z, 0); v[e] = (P3){p.x, p.y, p.z, (x + 60) * 3, (z + 60) * 3}; } flat_poly(v, 8, &tex[G_WALK], WET); }
static int bends(int i) { return fabs1(nd[i].r) > 0.012f || NODE[i].flags & (F_LEFT | F_RIGHT); }
static void stripe(float x0, float y0, float x1, float y1, float w, float dark, int inner, int v) {
    const int flat = fabs1(y1 - y0) < fabs1(x1 - x0); if (flat) { const float s = x0, t = x1; x0 = y0; x1 = y1; y0 = s; y1 = t; } if (y0 > y1) { float s = y0; y0 = y1; y1 = s; s = x0; x0 = x1; x1 = s; }
    const int top = flat ? W : H, side = flat ? H : W, a = imax(0, flo(y0)), b = imin(top, flo(y1) + 1), n = imax(1, (int)(w + 0.5f)), m = (int)(dark + 0.5f); if (a >= b) return;
    const float k = y1 - y0 > 0.01f ? (x1 - x0) * rcp(y1 - y0) : 0; int X = (int)((x0 + ((float)a - y0) * k) * 65536) - (n << 15); const int dX = (int)(k * 65536), up = flat ? 1 : FW, on = flat ? FW : 1; u8 *row = G + a * up;
    for (int y = a; y < b; y++, row += up, X += dX) { const int x = X >> 16, p = inner < 0 ? x - m : x, q = inner < 0 ? x + n : x + n + m, l = imax(0, p), r = imin(side, q); const int wa = imin(r, imax(l, x)), wb = imin(r, imax(l, x + n)); u8 *d = row + l * on; int i = l; U2 for (; i < wa; i++, d += on) *d = 6; U4 for (; i < wb; i++, d += on) *d = (u8)v; U2 for (; i < r; i++, d += on) *d = 6; }
}
/* Road edge. The edge has no mark, so the water does not mirror over it. Houses are drawn over the edge. */
static void curb(int n0, float o, int far_) {
    V3 a = at((n0 + far_ + 1) % NN, o, 0.08f);
    for (int k = far_; k >= -1; k--) {
        int i = (n0 + k + NN) % NN; const int b_ = bends(i) || bends((i + 1) % NN); if (!b_ && k > 10 && !bends((i + NN - 1) % NN)) { k--; i = (n0 + k + NN) % NN; }
        V3 b = at(i, o, 0.08f), c = b, d = a; a = b; if (c.z < 1 && d.z < 1) continue;
        if (c.z < 1) { const float t = (1 - c.z) / (d.z - c.z); c.x += (d.x - c.x) * t; c.y += (d.y - c.y) * t; c.z = 1; } if (d.z < 1) { const float t = (1 - d.z) / (c.z - d.z); d.x += (c.x - d.x) * t; d.y += (c.y - d.y) * t; d.z = 1; }
        const float f = FOC * rcp(c.z), g = FOC * rcp(d.z), x0 = CXF + c.x * f, x1 = CXF + d.x * g, y0 = HZN - c.y * f, y1 = HZN - d.y * g; if (fmax1(x0, x1) < -4 || fmin1(x0, x1) > (float)W + 4) continue;
        if ((y0 < 0 && y1 < 0) || (y0 > (float)H && y1 > (float)H)) continue; const float near_ = (f + g) * 0.5f, w = (b_ ? 0.34f : 0.20f) * near_; const int lie = fabs1(y1 - y0) < fabs1(x1 - x0), in = lie ? 1 : o > 0 ? -1 : 1;
        stripe(x0, y0, x1, y1, fmin1(lie ? w * 0.45f : w, 9), fmin1((lie ? 0.2f : 0.35f) * near_, 6), in, b_ ? 127 : 96);
    }
}
static void ribbon(int n0) {
    for (int k = smeared ? 24 : 34; k >= -1;) {
        int i = (n0 + k + NN) % NN; LN = 1; if ((i & 3) == 3 && k - 3 >= -1 && even4[i >> 2]) { i -= 3; LN = 4; k -= 4; } else k--;
        const float v = (float)(i * 24 & 1023), dv = 24 * (float)LN; if (k < 20) { strip(i, -11.4f, -8, 0, &dry, 14, 0, v, v + dv, WET); strip(i, 8, 11.4f, 0, &dry, 0, 14, v, v + dv, WET); }
        if (NODE[i].road == R_CROSS) strip(i, -8, 8, 0, &tex[R_CROSS], 0, 255.9f, 0, 63.9f, WET); else if (k < 12 && fabs1(nd[i].r) > 0.012f) for (int q = 0; q < 4; q++) strip(i, (float)(q * 4 - 8), (float)(q * 4 - 4), 0, &mid, (float)q * 63.97f, (float)(q + 1) * 63.97f, v, v + dv, WET); else strip(i, -8, 8, 0, &mid, 0, 255.9f, v, v + dv, WET);
    }
    LN = 1; if (!smeared) for (int e = -1; e < 2; e += 2) curb(n0, (float)e * 8, 28);
}
static void curbs_over(int n0) { float turn = 0; int k = 1; for (; k < 20 && fabs1(turn) < 0.35f; k++) turn += nd[(n0 + k) % NN].r; clipx = 0; for (int e = -1; e < 2; e += 2) curb(n0, (float)e * 8, k); }
static void bridge_rails(void) {
    if (cam.x > 900) for (int e = -1; e < 2; e += 2) for (int z = 384; z > -36; z -= 12) { const float x = 1000 + (float)e * 9.2f; if (spot(x, (float)z, 0).z > 0 || spot(x, (float)z - 12, 0).z > 0) side_(x, (float)z, x, (float)z - 12, 0, 1.05f, &tex[W_RAIL], 0, 120, 0, 15.9f, 0); }
}
static void rails(int n0) {
    for (int k = 26; k >= -1; k--) { const int i = (n0 + k + NN) % NN; if (NODE[i].flags & F_NARROW) for (int e = -1; e < 2; e += 2) along(i, (float)e * 7.2f, 0, 1.1f, &tex[W_STRIPE], (float)(i * 60 & 63), (float)(i * 60 & 63) + 60, 0, 15.9f, 0); }
    bridge_rails();
}
static void keep(Item *t, float x, float z, float half) {
    const V3 p = spot(x, z, 0); t->l = t->r = 0; if (p.z < 1) return; const float f = FOC * rcp(p.z); const int l = imax(0, flo(CXF + (p.x - half) * f)), r = imin(W, flo(CXF + (p.x + half) * f) + 2); if (l >= r || nkept + r - l > LEN(kept)) return;
    t->l = (short)l; t->r = (short)r; t->at = (short)nkept; for (int x_ = l; x_ < r; x_++) kept[nkept++] = clip_[x_];
}
static int free_at(const Item *t, V3 p) { if (p.z < 1) return 0; const float f = FOC * rcp(p.z); const int x = flo(CXF + p.x * f), y = flo(HZN - p.y * f); return x < t->l || x >= t->r || kept[t->at + x - t->l] > y; }
static float half_of(int id) { if (id >= V_LIGHT) return 1; if (id >= V_THING) { static const u8 R_[] = {11, 11, 3, 1, 11, 6, 1, 3, 12, 2, 25, 14, 3, 3, 6, 70, 36, 56, 9}; const int w = THING[id - V_THING].what; return R_[w]; } return PROP[id - V_PROP].kind == K_CAR ? 2.6f : 3; }
static void post_at(int i, float *x, float *z) { const float o = NODE[i].flags & F_LEFT ? -8.4f : 8.4f; *x = nd[i].x + nd[i].c * o; *z = nd[i].z - nd[i].s * o; }
static void put_item(const Item *t) {
    if (t->l >= t->r) return; const int id = t->id; clipx = kept + t->at - t->l; clip_fill = 0; clip_l = t->l; clip_r = t->r;
    if (id >= V_POST) {
        float x, z; post_at(id - V_POST, &x, &z); const V3 p = spot(x, z, 0); const float k = FOC * rcp(p.z), sx = CXF + p.x * k, w = 0.26f * k; bar(sx, HZN - (p.y + 1.15f) * k, sx, HZN - p.y * k, w + 2, 0); bar(sx, HZN - (p.y + 1.1f) * k, sx, HZN - (p.y + 0.62f) * k, w, 127); bar(sx, HZN - (p.y + 0.36f) * k, sx, HZN - p.y * k, w, 127);
    } else if (id >= V_END) {
        const V3 p = spot(CARX[id - V_END], CARZ[id - V_END], 0); const int row = flo(HZN - (p.y + 0.5f) * FOC * rcp(p.z)); int l = t->l, r = t->r; while (l < r && clipx[l] <= row) l++; while (r > l && clipx[r - 1] <= row) r--; if (l < r) { car_l = l == t->l ? 0 : l; car_r = r == t->r ? FW : r; car_put(id - V_END, seen[id - V_END].ghost ? 6 : 3); car_l = 0; car_r = FW; }
    } else if (id < V_THING) { const int i = id - V_PROP; const float x = PROP[i].x * 0.1f, z = PROP[i].z * 0.1f; if (free_at(t, spot(x + PROP[i].s * 0.024f, z + PROP[i].c * 0.024f, PROP[i].kind == K_LAMP ? 7.7f : 1))) prop_draw(i); }
    else if (id < V_LIGHT) { const Thing *q = &THING[id - V_THING]; if (q->what != G_LANTERN && q->what != G_STEAM && q->what != G_WIRE) thing_draw(id - V_THING); else if (free_at(t, spot(q->x * 0.1f, q->z * 0.1f, 3))) thing_draw(id - V_THING); }
    else { float x, z; where(id, &x, &z); const V3 p = spot(x, z, 0); if (free_at(t, spot(x, z, 4.5f))) { const float k = FOC * rcp(p.z); bar(CXF + p.x * k, HZN - (p.y + 5) * k, CXF + p.x * k, HZN - p.y * k, 0.12f * k, 44); bar(CXF + (p.x - 0.28f) * k, HZN - (p.y + 4.5f) * k, CXF + (p.x + 0.28f) * k, HZN - (p.y + 4.5f) * k, 1.1f * k, 20); if (blink >> 4 & 1) light_at(spot(x, z, 4.5f), 0.13f, 170); } }
}
static void town_draw(int n0) {
    IFOC = 1 / FOC; blink = (u32)tick; clipx = 0; nitem = nkept = 0; town_sky();
    const Place way_ = place((float)n0 * STEP, 0); const int spun = !shot.on && way_.s * cam.s + way_.c * cam.c < 0.80f; if (cam.x > 780 || cam.z < -200) water(); else if (cam.x > 735 && cam.z < 560) water(); if (cam.x > 735 && cam.z > -110 && cam.z < 560) shore(); if (cam.z > 480) square(); const u16 *const L = spun ? SPIN : VIS, *const T = spun ? SPIN_AT : VIS_AT, *v = L + T[n0 >> 2], *e = L + T[(n0 >> 2) + 1]; if (shot.on) { v = SEE; e = SEE + nsee; } for (; v < e; v++) { const int id = *v; if (id >= V_MARK) { if (id == V_MARK) tower(); else if (id == V_MARK + 1) wheel(); else chimney(); } else if (id >= V_POOL) ground_draw(id); else { float x, z; const float d = where(id, &x, &z); if (nitem < LEN(item) - NCAR - 80) { item[nitem].d = d - (id >= V_PROP ? 0.5f : shot.on && away(id) ? -0.02f : 0); item[nitem++].id = *v; } } }
    if (!shot.on) ribbon(n0); else if (shot.lead > 0) for (int k = 0; k < nseen; k++) { const Place p = seat(k); pool(spot(p.x + p.s * (2 + shot.lead), p.z + p.c * (2 + shot.lead), 0), shot.lead, 70); }
    for (int k = 1; k < nseen; k++) { const Place p = seat(k); CARX[k] = p.x; CARZ[k] = p.z; const float dx = p.x - cam.x, dz = p.z - cam.z, d = root(dx * dx + dz * dz); if (d < 330 && dx * cam.s + dz * cam.c > 1) { ITEM[nitem].d = d; ITEM[nitem++].id = (u16)(V_END + k); } }
    if (!shot.on) for (int k = 31; k >= -1; k--) {
        const int i = (n0 + k + NN) % NN, fl = NODE[i].flags; if (!(fl & (F_LEFT | F_RIGHT)) || fl & F_NARROW) continue; const float s = fl & F_LEFT ? 1 : -1; const V3 a = at(i, 9 * s, 0), b = at((i + 1) % NN, 9 * s, 0), p = at(i, -8.4f * s, 0); const float mx = (a.x + b.x) * 0.5f, mz = (a.z + b.z) * 0.5f;
        if (a.z > NEAR || b.z > NEAR) { ITEM[nitem].d = root(mx * mx + mz * mz); ITEM[nitem++].id = (u16)(V_RAIL + i); } if (p.z > 1.5f && k < 24 && fabs1(nd[i].r) > 0.012f) { ITEM[nitem].d = root(p.x * p.x + p.z * p.z); ITEM[nitem++].id = (u16)(V_POST + i); }
    }
    for (int gap = nitem > 500 ? 701 : nitem > 60 ? 23 : 4; gap > 0; gap = gap > 100 ? 132 * (gap > 200) + (gap <= 200 ? 57 : 0) : gap == 57 ? 23 : gap == 23 ? 10 : gap == 10 ? 4 : gap == 4 ? 1 : 0) for (int i = gap; i < nitem; i++) { const Item t = ITEM[i]; int j = i; for (; j >= gap && ITEM[j - gap].d > t.d; j -= gap) ITEM[j] = ITEM[j - gap]; ITEM[j] = t; }
    for (int x = 0; x < W + 2; x++) clip_[x] = (short)H;
    for (int i = 0; i < nitem; i++) { Item *t = &ITEM[i]; const int id = t->id; if (id >= V_RAIL && id < V_POST) {
            const int q = id - V_RAIL; const float s = NODE[q].flags & F_LEFT ? 9 : -9, u = (float)(q * 32 & 63); clipx = clip_; clip_fill = 1; { const float low = 1.25f * clampf((20 - t->d) / 13, 0, 1); along(q, s, low, 1.9f, &tex[W_STRIPE], u, u + 32, 0, 15.9f, 0); if (low > 0) along(q, s, 0, low, &tex[G_DARK], 0, 20, 0, 9, 0); }      along(q, s, 1.9f, 3.7f, &tex[G_DARK], 0, 20, 0, 9, 0); clip_fill = 0; continue; }
        if (id < V_PROP) { clipx = clip_; clip_fill = 1; 
            house_draw(id >> 2, id & 3, t->d);
        } else { float x, z; if (id >= V_END) { x = CARX[id - V_END]; z = CARZ[id - V_END]; } else if (id >= V_POST) post_at(id - V_POST, &x, &z); else where(id, &x, &z); keep(t, x, z, id >= V_POST ? 0.6f : id >= V_END ? 2.6f : half_of(id));
        } }
    clipx = 0; if (shot.on) bridge_rails(); else rails(n0); for (int i = nitem - 1; i >= 0; i--) if (ITEM[i].id >= V_PROP && !(ITEM[i].id >= V_RAIL && ITEM[i].id < V_POST)) put_item(&ITEM[i]); clipx = 0;
}
static void town_nodes(void) {
    for (int i = 0; i < NN; i++) { NODE[i].y = (short)(ground(NODE[i].x / 30.0f, NODE[i].z / 30.0f) * 100); NODE[i].flags &= F_LEFT | F_RIGHT | F_NARROW; NODE[i].road = R_MAIN; for (int j = 0; j < njunc; j++) { const float dx = NODE[i].x / 30.0f - JUNCTION[j][0] * 0.1f, dz = NODE[i].z / 30.0f - JUNCTION[j][1] * 0.1f, d = root(dx * dx + dz * dz); if (d > 8.5f && d < 14.5f && fmin1(fabs1(dx), fabs1(dz)) < 1) NODE[i].road = R_CROSS; } }
}
