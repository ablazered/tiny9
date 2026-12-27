enum { HILLS, DAM, ISLES, BRIDGE, PEAKS, SWAMP, NPLACE };
static int place_now;
static float SEA = 0.90f, PIER = 7, SIDE = 0.9f, INSET = 0.23f;
static int surf[STR], wx0, wx1, wy0, wy1;            /* Bounding box of the wood. wx1 = 0 means there is no wood. */
static float fsin(float a);                         /* a in turns */
static void bury(void);
static void fill(int x, int y0, int y1, int t) { for (int y = y0 < 0 ? 0 : y0; y < y1 && y < GH; y++) C(x, y) = (u8)t; }
static float ramp(float d, float a, float b) { d = (d - a) / (b - a); return d < 0 ? 0 : d > 1 ? 1 : d * d * (3 - 2 * d); }
static void timber(int x0, int x1, int y0, int y1) {
    for (int x = x0; x < x1; x++) fill(x, y0, y1, WOOD);
    if (!wx1) { wx0 = x0; wx1 = x1; wy0 = y0; wy1 = y1; }
    if (x0 < wx0) wx0 = x0;
    if (x1 > wx1) wx1 = x1;
    if (y0 < wy0) wy0 = y0;
    if (y1 > wy1) wy1 = y1;
}
static void world_new(int xa, int xb, int *ya, int *yb) {
    const float h = (float)GH, u = h / 120, w = (float)GW / 200, p1 = rf(), p2 = rf(), da = rs() * h * 0.02f, mid = (float)(xa + xb) / 2 + (place_now == HILLS ? rs() * 12 : 0);
    const float base = h * (place_now == DAM ? 0.70f : place_now == PEAKS ? 0.54f : place_now == SWAMP ? 0.66f : 0.60f + rs() * 0.03f), dep = h * (0.21f + 0.06f * rf()), bump = rf() < 0.45f ? h * (0.10f + 0.12f * rf()) : 0;
    const int sea = (int)(h * (place_now == ISLES ? 0.65f : place_now == BRIDGE ? SEA : 2));
    for (int i = 0; i < STR * MAXH; i++) cell[i] = AIR;
    for (int i = 0; i < MAXH + 2; i++) { awake[i] = next_awake[i] = 0; dirty[i] = blocks; }
    np = 0; wx1 = 0;
    for (int x = 0; x < STR; x++) {
        const float f = (float)x, d = f < (float)xa ? (float)xa - f : f - (float)xa, d2 = f < (float)xb ? (float)xb - f : f - (float)xb, dn = d < d2 ? d : d2, m = f < mid ? mid - f : f - mid, own = d < d2 ? base + da : base - da;
        float y, flat = 17, soft = 5;
        switch (place_now) {
        case HILLS:
            if (f <= (float)xa) y = base + da + dep * SIDE * (0.5f - 0.5f * fsin(0.25f + 0.5f * ((float)xa - f) / (float)xa));
            else if (f >= (float)xb) y = base - da + dep * SIDE * (0.5f - 0.5f * fsin(0.25f + 0.5f * (f - (float)xb) / (float)(GW + 1 - xb)));
            else {
                float t = f < mid ? (f - (float)xa) / (mid - (float)xa) : ((float)xb - f) / ((float)xb - mid), bot = base + dep, q;
                y = bot + (own - bot) * (0.5f + 0.5f * fsin(0.25f + 0.5f * t)); q = m / 17; if (q < 1) y -= bump * (1 - q * q) * (1 - q * q);
            }
            break;
        case DAM: y = base + 7 * u * ramp(dn, 17, 26) - 14 * u * (1 - ramp(m, 27 * w, 36 * w)) - (m > 60 * w ? 22 * u * ramp(dn, 26, 46) : 0); break;
        case ISLES: y = base + h * 0.29f * ramp(dn, 14, 38) - 16 * u * (1 - ramp(m, 2, 20)); break;
        case BRIDGE: y = h * 0.93f - (h * 0.93f - own - 4) * (1 - ramp(dn, PIER, PIER + 4)) - (h * 0.93f - own - 4) * (1 - ramp(m, 4, 8)); if (f < 15 * w || f > (float)GW - 14 * w) y = own + 4; flat = 0; break;
        case PEAKS: y = own + h * 0.36f * (1 - (1 - ramp(dn, 14, 38)) * (1 - ramp(dn, 14, 38))); { float q = m / (15 * w); if (q < 1) y -= h * 0.22f * (1 - q); } flat = 15; soft = 3; break;
        default: y = base + 6 * u + 3 * u * fsin(f / 41 + p2) + 2 * u * fsin(f / 17 + p1); flat = 16; soft = 8;
        }
        if (place_now != BRIDGE) y += 1.6f * fsin(f / 37 + p1) + 0.9f * fsin(f / 13 + p2);
        if (dn < flat + soft) { float k = dn < flat ? 1 : (flat + soft - dn) / soft; y += (own - y) * k; }
        if (y > h - 4) y = h - 4;
        surf[x] = (int)y;
        fill(x, surf[x], GH, EARTH); fill(x, sea, surf[x], WATER);
        if (place_now == SWAMP) {
            int top = (int)(base + 7 * u);
            if (dn > 19) fill(x, surf[x], surf[x] + (int)(17 * u * ramp(dn, 19, 27)), MUD);
            fill(x, top, surf[x], WATER);
        }
        C(x, GH) = ROCK;
    }
    if (place_now == DAM) {
        int a = (int)(mid - 25 * w), b = (int)(mid + 25 * w), top = (int)(base - 34 * u), low = 0;
        for (int x = a; x <= b; x++) if (surf[x] > low) low = surf[x];
        for (int x = a; x <= b + 3; x++) fill(x, top + 2, surf[x], WATER);
        for (int k = 0; k < 2; k++) for (int x = k ? b : a, e = x + 4; x < e; x++) timber(x, x + 1, top, surf[x]);
    }
    if (place_now == BRIDGE) {
        int y0 = surf[xa] - 4, y1 = surf[xb] - 4;
        for (int x = 1; x <= GW; x++) { int y = x < xa + 20 ? y0 : x > xb - 20 ? y1 : y0 + (y1 - y0) * (x - xa - 20) / (xb - xa - 40); timber(x, x + 1, y, surf[x] < y + 9 ? surf[x] : y + 4); }
        surf[xa] = y0; surf[xb] = y1;
    }
    for (int y = 0; y <= GH; y++) C(0, y) = C(GW + 1, y) = ROCK;
    for (int i = 0; i < GW * GH / 90; i++) {
        int x = 3 + (int)(ru() % (u32)(GW - 5)), y = (int)(ru() % (u32)(GH - 3)), k = 1 + (int)(ru() & 1);
        for (int j = 0; j <= k; j++) if (T(x + j, y) == EARTH && T(x, y - (y > 2 ? 3 : 0)) == EARTH) C(x + j, y) |= PEBBLE;
    }
    for (int x = 1; x <= GW; x++) if (T(x, surf[x]) == EARTH && surf[x] > 0 && T(x, surf[x] - 1) == AIR && ru() % 5 != 0) C(x, surf[x]) = EARTH | GRASS;
    bury();
    *ya = surf[xa]; *yb = surf[xb];
}

/* Wood too far from its supporting earth falls (limit: REACH). Distance: a sideways step counts 1, a step down from wood above counts 2. */
static float REACH = 0.115f;
static void wood_step(void) {
    static u8 far[STR * MAXH];
    if (!wx1 || tick & 7) return;
#define FAR(x, y) far[(y) * STR + (x)]
#define NEAR(x, y, c) if (T(x, y) == WOOD && FAR(x, y) + (c) < v) v = FAR(x, y) + (c)
    for (int y = wy0; y < wy1; y++) for (int x = wx0; x < wx1; x++) FAR(x, y) = 200;
    for (int pass = 0; pass < 3; pass++) {
        for (int y = wy1 - 1; y >= wy0; y--) for (int x = wx0; x < wx1; x++) if (T(x, y) == WOOD) { int b = T(x, y + 1), v = FAR(x, y); if (b == EARTH || b == ROCK || b == MUD) v = 0; NEAR(x, y + 1, 0); if (x > wx0) NEAR(x - 1, y, 1); FAR(x, y) = (u8)v; }
        for (int y = wy0; y < wy1; y++) for (int x = wx1 - 1; x >= wx0; x--) if (T(x, y) == WOOD) { int v = FAR(x, y); if (x + 1 < wx1) NEAR(x + 1, y, 1); if (y > wy0) NEAR(x, y - 1, 2); FAR(x, y) = (u8)v; }
    }
    const int reach = (int)(REACH * (float)GW);
    for (int y = wy1 - 1; y >= wy0; y--) for (int x = wx0; x < wx1; x++) if (T(x, y) == WOOD && FAR(x, y) > reach && spawn(WOOD, 1, (float)x + 0.5f, (float)y, rs() * 0.5f, rf() * 0.5f)) { put(x, y, AIR); ev_crack++; }
#undef NEAR
#undef FAR
}
