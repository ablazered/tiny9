/* A way through the city. The driven way is copied here, forward or reversed. */
enum { R_PLAIN = R_MAIN + 100, O_TREE = 0, O_LAMP, O_TLIGHT, O_HOTEL, O_CASA, O_BOWL, O_NEKO, O_EYES, O_KOI, O_CHEV, O_CROWD, O_GATE, O_PYLON };
typedef struct { short x, z, y; u8 road, flags; } Node;           /* 1/30 m, height in cm */
typedef struct { short n; u8 len; s8 side; short off, h; s8 front, base; u8 u; } Block;
typedef struct { short n; s8 side; u8 kind; short off, a, b; } Obj;
#include "ways.h"
static Node NODE[MAXN]; static Block BLOCK[MAXB]; static Obj OBJ[MAXO]; static int NN = 1, NBLOCK, NOBJ;
#define STEP 6.0f
enum { FAR = 66, F_TUNNEL = 1, F_DECK = 2, F_UNDER = 4, F_RAIL = 8, F_LEFT = 16, F_RIGHT = 32, F_CROSS = 64, F_NARROW = 128 };
static struct { float x, z, y, s, c, r; } nd[MAXN + 1];           /* Node position, heading there (sine and cosine, clockwise from north) and bend to the next node in radians. */
static short block_at[MAXN][2], obj_at[MAXN + 1];
static struct { float x, y, z, s, c; } cam;
typedef struct { float x, y, z; } V3;
#define LEAVE_OUT 0
static int LN = 1;
static u8 even4[MAXN / 4 + 1];
static void sky_new(int part);
static int load_step(int step) {
    if (step < NTEX && !ART[step].b) return 1;
    if (step < NTEX) { tex_load(&tex[step], ART[step].b, ART[step].w, ART[step].h, ART[step].key); if (step >= R_MAIN) tex_mark(&tex[step]); else if (step != SKY && step != T_ROOF && step != B_UNDER) tex_turn(&tex[step]); return 1; }
    step -= NTEX; if (step < 8) { sky_new(step); return 1; }
    return 0;
}
static void town_nodes(void);
static void city_new(const Way *w, int back) {
    NN = w->nn; NBLOCK = w->nblock; NOBJ = w->nobj; const int e = w->end / 6;
    for (int i = 0; i < NN; i++) {
        Node q = w->node[back ? (e - i + NN) % NN : i]; if (back) { const Node *p = &w->node[(e - i - 1 + NN) % NN]; q.road = p->road; q.flags = (u8)((p->flags & ~(F_LEFT | F_RIGHT)) | (p->flags & F_LEFT ? F_RIGHT : 0) | (p->flags & F_RIGHT ? F_LEFT : 0)); } NODE[i] = q;
    }
    for (int i = 0; i < NBLOCK; i++) { Block q = w->block[i]; if (back) { q.n = (short)((e - q.n - q.len + NN * 2) % NN); q.side = (s8)-q.side; } BLOCK[i] = q; }
    if (!back) for (int i = 0; i < NOBJ; i++) OBJ[i] = w->obj[i];
    else for (int pass = 0, n = 0; pass < 2; pass++) for (int i = NOBJ - 1; i >= 0; i--) { Obj q = w->obj[i]; if ((q.n > e) != pass) continue; q.n = (short)((e - q.n + NN) % NN); q.side = (s8)-q.side; OBJ[n++] = q; }
    town_nodes();
    for (int i = 0; i <= NN; i++) { int k = i % NN; nd[i].x = NODE[k].x / 30.0f; nd[i].z = NODE[k].z / 30.0f; nd[i].y = NODE[k].y / 100.0f; }
    for (int i = 0; i < NN; i++) { int a = i ? i - 1 : NN - 1, b = i + 1; float dx = nd[b].x - nd[a].x, dz = nd[b].z - nd[a].z, k = 1 / root(dx * dx + dz * dz); nd[i].s = dx * k; nd[i].c = dz * k; }
    nd[NN].s = nd[0].s; nd[NN].c = nd[0].c; for (int i = 0; i < NN; i++) nd[i].r = nd[i + 1].s * nd[i].c - nd[i + 1].c * nd[i].s;
    for (int g = 0; g < NN / 4; g++) {
        const int a = g * 4; const float x0 = nd[a].x, z0 = nd[a].z, y0 = nd[a].y, dx = (nd[a + 4].x - x0) / 4, dz = (nd[a + 4].z - z0) / 4, dy = (nd[a + 4].y - y0) / 4; int ok = 1;
        for (int k = 1; k < 4; k++) ok &= fabs1(nd[a + k].x - x0 - dx * (float)k) + fabs1(nd[a + k].z - z0 - dz * (float)k) < 0.04f && fabs1(nd[a + k].y - y0 - dy * (float)k) < 0.04f && NODE[a + k].road == NODE[a].road && NODE[a + k].flags == NODE[a].flags;
        even4[g] = (u8)(ok && NODE[a].road != R_CROSS && !(NODE[a].flags & F_RAIL));
    }
    for (int i = 0; i < NN; i++) block_at[i][0] = block_at[i][1] = -1;
    for (int b = 0; b < NBLOCK; b++) for (int k = 0; k < BLOCK[b].len; k++) block_at[(BLOCK[b].n + k) % NN][BLOCK[b].side > 0] = (short)b;
    for (int i = 0, o = 0; i <= NN; i++) { while (o < NOBJ && OBJ[o].n < i) o++; obj_at[i] = (short)o; }
}
INL V3 at(int i, float o, float h) { V3 p; float x = nd[i].x + nd[i].c * o - cam.x, z = nd[i].z - nd[i].s * o - cam.z; p.x = x * cam.c - z * cam.s; p.z = x * cam.s + z * cam.c; p.y = nd[i].y + h - cam.y; return p; }
static void strip(int i, float o0, float o1, float h, const Tex *t, float u0, float u1, float v0, float v1, int fl) {
    if (LEAVE_OUT & 4) return;
    V3 a = at(i, o0, h), b = at(i, o1, h), c = at(i + LN, o1, h), d = at(i + LN, o0, h); P3 q[4] = {{a.x, a.y, a.z, u0, v0}, {b.x, b.y, b.z, u1, v0}, {c.x, c.y, c.z, u1, v1}, {d.x, d.y, d.z, u0, v1}}; flat_poly(q, 4, t, fl);
}
static void along(int i, float o, float h0, float h1, const Tex *t, float u0, float u1, float v0, float v1, int fl) { V3 a = at(i, o, h0), b = at(i + LN, o, h0); wall(a.x, a.z, b.x, b.z, a.y, b.y, a.y + h1 - h0, b.y + h1 - h0, t, u0, u1, v0, v1, fl); }
static void lamp(V3 p, float size, int amp) {
    if (p.z < 1) return;
    float k = FOC * rcp(p.z), x = CXF + p.x * k, y = HZN - p.y * k, r = size * k; if (x < -60 || x > (float)W + 60 || y < -40 || y > (float)H) return;
    float h = clampf(r * 5, 3, 30); halo(x, y, h, h, amp); if (r > 1) halo(x, y, h * 1.8f, fmax1(1.5f, r * 0.8f), amp); r = clampf(r, 0.8f, 6); bar(x, y - r * 0.4f, x, y + r * 0.4f, r * 2, 127);
}
/* Per 8 columns: the top row of the near walls that reach the ground. Sky and nodes beyond NEARK are not drawn below that row. */
enum { NEARK = 10 }; static int slow_all;
enum { SKYW = 1648, SKYH = 153 }; static u8 sky_big[SKYW * SKYH]; static int half_, cam_near;
typedef struct __attribute__((packed)) { u32 v; } Loose;
static void sky_new(int part) { const u8 *T = tex[SKY].m[0]; for (int y = part * SKYH / 8; y < (part + 1) * SKYH / 8; y++) for (int x = 0; x < SKYW; x++) sky_big[y * SKYW + x] = T[(y * 96 / SKYH) * 1024 + x * 1024 / SKYW]; }
static void (*car_hook)(int node); static int close;

static u8 beam[64 * 100];                           /* The player's headlights on the road, 4 x 2 pixels per cell. */
static u8 pud[64 * 64];
static void wet_new(void) {
    for (int y = 0; y < 64; y++) for (int x = 0; x < 100; x++) {
        float d = (float)y / 64, wd = 0.05f + d * 0.62f, u = ((float)x - 49.5f) / 50 / wd, a = 1 - u * u * 0.9f; if (a < 0) a = 0; beam[y * 100 + x] = (u8)(clampf(a * (d < 0.05f ? d * 20 : 1) * (56 * (1 - d) * (1 - d) + 4), 0, 127));
    }
    float c[17][17]; for (int y = 0; y < 17; y++) for (int x = 0; x < 17; x++) c[y][x] = (float)(hash((u32)((y & 15) * 16 + (x & 15) + 77)) & 1023) / 1023;
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { float fx = (float)(x & 3) / 4, fy = (float)(y & 3) / 4; int i = x >> 2, j = y >> 2; float v = (c[j][i] * (1 - fx) + c[j][i + 1] * fx) * (1 - fy) + (c[j + 1][i] * (1 - fx) + c[j + 1][i + 1] * fx) * fy; pud[y * 64 + x] = (u8)(v < 0.33f ? 1 : v < 0.6f ? 2 : 3); }
}
static int beam_off;
NOINL static void wet(float way) {
    const int h0 = imax(0, flo(HZN) + 1), n = W >> 2, bx = 50 - (int)CXF / 2; const float v[4] = {CXF, FOC, 1.78f, way}; reflect(h0, 0, pud, (int)sizeof pud, v, (int)sizeof v); if (beam_off) return;
    int x0 = 0; while (x0 * 2 + bx < 0) x0 += 2; int x1 = x0; while (x1 < n && x1 * 2 + bx < 98) x1 += 2;
    for (int y = h0; y < H; y++) {
        const u8 *b = beam + imin(63, (((y - h0) & ~1) + 1) * 64 / (H - h0)) * 100 + bx; u32 *d = Gw + y * FWW;
        U4 for (int x = x0; x < x1; x++) { const u32 g = d[x], h = g & HI1; if (h) d[x] = add4(g & LO7, (b[x * 2] * 0x01010101u) & ((h >> 7) * 127)) | h; }
    }
}
static void streak(float x, float y, float len, float w, int v) {
    int y0 = imax(0, flo(y)), y1 = imin(H, flo(y + len)); for (int yy = y0; yy < y1; yy++) {
        float t = ((float)yy - y) / len; int a = (int)((float)v * (1 - t) * (0.55f + 0.45f * (float)(hash((u32)yy * 7) & 255) / 255)), j = (int)(hash((u32)yy * 3) & 3) - 1; if (a < 4) continue;
        int x0 = imax(0, flo(x - w * 0.5f) + j), x1 = imin(W, flo(x + w * 0.5f) + j + 1); u8 *d = G + yy * FW; for (int xx = x0; xx < x1; xx++) if (d[xx] & 128) lit(d + xx, a);
    }
}
static void doubled(int x0, int x1, int y0) {
    for (int y = y0; y < H; y++) { const u32 *s = half_w + (y >> 1) * FWW + (x0 >> 1); u32 *d = full_w + y * FWW + x0; U2 for (int x = (x1 - x0) >> 1; x > 0; x--, d += 2) { const u32 p = *s++; u32 i = p & 0xffffu, j = p >> 16; i = (i | i << 8) & 0x00ff00ffu; j = (j | j << 8) & 0x00ff00ffu; d[0] = i | i << 8 | HI1; d[1] = j | j << 8 | HI1; } }
}
static u32 sm_[50 * 150];
static void zoom_blur(float amount, float cx, float cy) { const float v[3] = {cx, cy, amount}; smear(sm_, (int)sizeof sm_, v, (int)sizeof v); }
