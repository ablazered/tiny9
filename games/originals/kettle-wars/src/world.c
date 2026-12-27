/* Water and earth as cells (1 cell = 2x2 screen pixels) and particles. Both amounts are conserved. Mud: 1 earth + 1 water unit in one cell. */
enum { AIR, EARTH, MUD, WATER, KET, ROCK, WOOD, TYPE = 7, PEBBLE = 8, GRASS = 32 };
enum { STR = 256, MAXH = 202, NP = 640 };
#define C(x, y) cell[(y) * STR + (x)]
#define T(x, y) (C(x, y) & TYPE)
#define SOLID(t) ((t) == EARTH || (t) == MUD || (t) == ROCK || (t) == WOOD)

static u8 cell[STR * MAXH];
static u32 awake[MAXH + 2], next_awake[MAXH + 2];
static u32 dirty[MAXH + 2], blocks;
static int tick, GW, GH;                                  /* Playfield cells: x 1..GW, y 0..GH-1. Column 0, column GW+1 and row GH are rock. */
static u32 rng = 2463534242u;
static u32 ru(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static float rf(void) { return (float)(ru() >> 9) * (1.0f / 8388608.0f); }
static float rs(void) { return rf() * 2 - 1; }
static int one_in(int n) { return (int)((ru() >> 8) % (u32)n) == 0; }

static float root(float a) {
    union { float f; u32 i; } u = {a};
    if (a <= 0) return 0;
    u.i = 0x5f3759dfu - (u.i >> 1); u.f *= 1.5f - 0.5f * a * u.f * u.f; u.f *= 1.5f - 0.5f * a * u.f * u.f;
    return a * u.f;
}

static void wake(int x, int y) {
    u32 m = 1u << ((x - 1) >> 3 & 31) | 1u << ((x + 1) >> 3 & 31);
    if (y > 0) next_awake[y - 1] |= m;
    next_awake[y] |= m; next_awake[y + 1] |= m;
}
static void touch(int x, int y) {
    u32 m = (1u << ((x - 2) >> 3 & 31) | 1u << (x >> 3 & 31)) & blocks;
    if (y > 1) dirty[y - 2] |= m;
    if (y > 0) dirty[y - 1] |= m;
    dirty[y] |= m; dirty[y + 1] |= m;
}
static void put(int x, int y, int c) { C(x, y) = (u8)c; wake(x, y); touch(x, y); }
static void swap(int x, int y, int x2, int y2) { u8 a = C(x, y); C(x, y) = C(x2, y2); C(x2, y2) = a; wake(x, y); wake(x2, y2); touch(x, y); touch(x2, y2); }

typedef struct { float x, y, vx, vy; u8 kind, mass, owner, link; short age; } Part;   /* kind: 0 (free slot), EARTH, MUD or WATER. link: joined to the previous particle of the same jet. */
static Part part[NP];
static int np;
static Part *spawn(int kind, int mass, float x, float y, float vx, float vy) {
    if (np >= NP) return 0;
    Part *p = &part[np++];
    p->x = x; p->y = y; p->vx = vx; p->vy = vy; p->kind = (u8)kind; p->mass = (u8)mass; p->owner = 2; p->link = 0; p->age = 0;
    return p;
}

static void place(int c, int n, int x, int y) {
    if (x < 1) x = 1;
    if (x > GW) x = GW;
    if (y >= GH) y = GH - 1;
    if (y < 0) y = 0;
    for (int up = 0; n > 0 && y - up >= 0; up++)
        for (int k = 0; k <= 2 * (up < 5 ? up : 5) && n > 0; k++) {
            int xx = x + ((k & 1) ? (k + 1) / 2 : -k / 2);
            if (xx >= 1 && xx <= GW && T(xx, y - up) == AIR) { put(xx, y - up, c); n--; }
        }
    for (int yy = 0; n > 0 && yy < GH; yy++) for (int xx = 1; n > 0 && xx <= GW; xx++) if (T(xx, yy) == AIR) { put(xx, yy, c); n--; }
}

static int passable(int t) { return t == AIR || t == WATER; }
static int flowed;

static void water_step(int x, int y) {
    int f = 0;
    while (f < 4 && T(x, y + f + 1) == AIR) f++;
    if (f) { swap(x, y, x, y + f); flowed++; return; }
    int l = 1, r = 1, al = T(x - 1, y) == AIR, ar = T(x + 1, y) == AIR;
    if (!al && !ar) return;
    if (ru() & 0x1000) { wake(x, y); return; }        /* In half of the calls, only keep the edge cell awake. The search is repeated because a drop can open far away. */
    for (; al || ar;) {
        if (al) { if (T(x - l, y + 1) == AIR) break; al = T(x - ++l, y) == AIR; }
        if (ar) { if (T(x + r, y + 1) == AIR) break; ar = T(x + ++r, y) == AIR; }
    }
    if (!al && !ar) { wake(x, y); return; }
    int d = al && T(x - l, y + 1) == AIR ? -1 : 1, k = d < 0 ? l : r, below = T(x, y + 1);
    flowed++;
    if (below == EARTH && one_in(16)) { put(x, y + 1, MUD | (C(x, y + 1) & PEBBLE)); put(x, y, AIR); return; }
    if (below == MUD && one_in(5) && T(x + d, y) == AIR) { put(x + d, y, C(x, y + 1)); put(x, y + 1, WATER); put(x, y, AIR); return; }
    if (k > 7) swap(x, y, x + d * 7, y); else swap(x, y, x + d * k, y + 1);
}
static void mud_step(int x, int y) {
    int b = T(x, y + 1);
    if (b == AIR) { swap(x, y, x, y + 1); return; }
    if (b == WATER) { if (ru() & 256) swap(x, y, x, y + 1); else wake(x, y); return; }
    int d = ru() & 512 ? 1 : -1;
    for (int i = 0; i < 2; i++, d = -d) {
        if (!passable(T(x + d, y))) continue;
        if (passable(T(x + d, y + 1))) { if (ru() & 1024) swap(x, y, x + d, y + 1); else wake(x, y); return; }
        if (T(x, y - 1) != AIR || T(x + d, y) != AIR) continue;
        for (int k = 2; k <= 3 && passable(T(x + d * k, y)); k++)
            if (passable(T(x + d * k, y + 1))) { if (one_in(10)) swap(x, y, x + d * k, y + 1); else wake(x, y); return; }
    }
}
static void earth_step(int x, int y) {
    if (passable(T(x, y + 1))) {
        if (SOLID(T(x - 1, y)) && SOLID(T(x + 1, y)) && !one_in(9)) { wake(x, y); return; }
        swap(x, y, x, y + 1); return;
    }
    int d = ru() & 512 ? 1 : -1;
    for (int i = 0; i < 2; i++, d = -d)
        if (passable(T(x + d, y)) && passable(T(x + d, y + 1)) && y + 2 <= GH && passable(T(x + d, y + 2))) {
            if (ru() & 1024) swap(x, y, x + d, y + 1); else wake(x, y);
            return;
        }
}
static void cells_step(void) {
    static int flip;
    flip ^= 1;
    for (int y = 0; y < GH; y++) { awake[y] = next_awake[y]; next_awake[y] = 0; }
    for (int y = GH - 1; y >= 0; y--) {
        u32 a = awake[y];
        if (!a) continue;
        for (int i = 0; i < 32; i++) {
            int b = flip ? i : 31 - i;
            if (!(a >> b & 1)) continue;
            const u32 *w = (const u32 *)&C(b * 8, y);
            if (!(w[0] | w[1])) continue;
            for (int j = 0; j < 8; j++) {
                int x = b * 8 + (flip ? j : 7 - j), t = T(x, y);
                if (t == AIR || t >= KET || x < 1 || x > GW) continue;
                if (t == WATER) water_step(x, y); else if (t == EARTH) earth_step(x, y); else mud_step(x, y);
            }
        }
    }
}

static void level_step(void) {
    static short top[STR];
    for (int b = 0; b < STR; b += 8) {
        int y = 0; const u32 *w = (const u32 *)&C(b, 0);
        while (y < GH && !(w[0] | w[1])) { y++; w += STR / 4; }
        for (int x = b; x < b + 8; x++) { int q = y; while (q < GH && T(x, q) == AIR) q++; top[x] = (short)q; }
    }
    for (int pass = 0; pass < 2; pass++) for (int i = 1; i < GW; i++) {
        int x = pass ? GW - i : i, l = top[x], r = top[x + 1], d = r - l, from = d > 0 ? x : x + 1, to = d > 0 ? x + 1 : x;
        if (d < 0) d = -d;
        if (d < 2) continue;
        int k = d / 2 > 5 ? 5 : d / 2, a = top[from], b = top[to];
        if (b < GH && T(to, b) == KET) continue;
        while (k-- > 0 && T(from, a) == WATER) { put(from, a++, AIR); put(to, --b, WATER); flowed++; }
        top[from] = (short)a; top[to] = (short)b;
    }
}

static float DIG = 0.18f; static int TOUGH = 2;
static int splash_ev, ev_crack; static float dig_ev;
static void hit_ground(Part *p, int cx, int cy) {
    float v2 = p->vx * p->vx + p->vy * p->vy, nx = 0, ny = -0.6f;
    for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) {
        int x = cx + i, y = cy + j;
        if (x >= 1 && x <= GW && y >= 0 && y < GH && passable(T(x, y))) { nx += (float)i; ny += (float)j; }
    }
    float n = 1.0f / root(nx * nx + ny * ny + 0.01f), sp = root(v2);
    nx *= n; ny *= n;
    float e = p->kind == WATER ? DIG * (float)p->mass * v2 : 0;
    int units = p->mass, dig = (int)e; if (rf() < e - (float)dig) dig++;
    dig_ev += (float)dig;
    for (int k = 0; k < dig * 3 && dig > 0; k++) {
        int x = cx + (int)(rs() * 2.6f + p->vx * 0.25f), y = cy + (int)(rs() * 2.2f + p->vy * 0.2f);
        if (x < 1 || x > GW || y < 1 || y >= GH) continue;
        int t = T(x, y);
        if (t == WOOD) {
            if (one_in(TOUGH)) { spawn(WOOD, 1, (float)x + 0.5f, (float)y, nx * sp * 0.4f + rs(), ny * sp * 0.4f - rf() * 1.5f); put(x, y, AIR); ev_crack++; }
            dig--; continue;
        }
        if (t != EARTH && t != MUD) continue;
        dig--;
        if (t == EARTH && units > 0 && (ru() & 768) == 0) { put(x, y, MUD | (C(x, y) & PEBBLE)); units--; continue; }
        Part *q = spawn(t, 1, (float)x + 0.5f, (float)y, nx * sp * (0.15f + 0.3f * rf()) + rs() * 0.8f, ny * sp * (0.2f + 0.35f * rf()) - 0.3f - rf() * 0.8f);
        if (q) { q->owner = C(x, y) & PEBBLE; put(x, y, AIR); }
    }
    if (p->kind == WATER) {
        for (int k = 0; k < p->mass && units > 0; k++) if (sp > 1.5f && (ru() & 256)) {
            Part *q = spawn(WATER, 1, p->x, p->y, nx * sp * 0.35f * rf() + rs() * 1.3f, ny * sp * (0.2f + 0.3f * rf()) - rf() * 0.9f);
            if (q) units--;
        }
        splash_ev += p->mass;
    }
    place(p->kind == EARTH ? EARTH | (p->owner & PEBBLE) : p->kind, units, (int)p->x, (int)p->y);
}

static float GRAV = 0.21f;
static int body_hit(Part *p);
static void parts_step(void) {
    for (int i = 0; i < np; i++) {
        Part *p = &part[i];
        if (!p->kind) continue;
        p->age++; p->vy += GRAV;
        float ax = p->vx < 0 ? -p->vx : p->vx, ay = p->vy < 0 ? -p->vy : p->vy;
        int n = (int)(ax > ay ? ax : ay) + 1; float q = 1.0f / (float)n, dx = p->vx * q, dy = p->vy * q;
        for (int k = 0; k < n; k++) {
            float ox = p->x, oy = p->y;
            p->x += dx; p->y += dy;
            if (p->x < 1.0f) { p->x = 1.0f; p->vx *= -0.3f; dx = -dx * 0.3f; }
            if (p->x > (float)GW + 0.9f) { p->x = (float)GW + 0.9f; p->vx *= -0.3f; dx = -dx * 0.3f; }
            int x = (int)p->x, y = p->y < 0 ? -1 : (int)p->y;
            if (y < 0) continue;
            if (p->kind == WOOD) { if (y >= GH || (T(x, y) != AIR && T(x, y) != WOOD)) { p->kind = 0; break; } continue; }
            if (y >= GH) { p->x = ox; p->y = oy; hit_ground(p, x, GH - 1); p->kind = 0; break; }
            if (p->age > 3 && body_hit(p)) { p->kind = 0; break; }
            int t = T(x, y);
            if (t == AIR) continue;
            if (t == KET) { p->x = ox; p->y = oy; place(p->kind == EARTH ? EARTH | (p->owner & PEBBLE) : p->kind, p->mass, (int)ox, (int)oy < 0 ? 0 : (int)oy); p->kind = 0; break; }
            if (t == WATER) {
                float s = p->vx * p->vx + p->vy * p->vy;
                if (s > 3 && T(x, y > 0 ? y - 1 : 0) == AIR && (ru() & 256)) {
                    Part *d = spawn(WATER, 1, (float)x + 0.5f, (float)y - 1, rs() * 1.2f + p->vx * 0.1f, -0.8f - rf() * (s > 25 ? 2.4f : 1.5f));
                    if (d) { put(x, y, AIR); splash_ev++; }
                }
                float keep = p->mass > 1 ? 0.86f : 0.6f;
                p->vx *= keep; p->vy *= keep; dx *= keep; dy *= keep;
                if (s < 1.2f) { place(p->kind == EARTH ? EARTH | (p->owner & PEBBLE) : p->kind, p->mass, x, y); p->kind = 0; break; }
                continue;
            }
            p->x = ox; p->y = oy; hit_ground(p, x, y); p->kind = 0; break;
        }
    }
    int m = 0, cut = 0;                             /* Keep the particle order, because jets are drawn between neighboring particles. */
    for (int i = 0; i < np; i++) { if (!part[i].kind) { cut = 1; continue; } part[m] = part[i]; if (cut) part[m].link = 0; cut = 0; m++; }
    np = m;
}

