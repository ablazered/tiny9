/* The far picture of each place, built in three parts (one part per update) while steam covers the screen. */
static const u8 BAYER[8][8] = {{0, 32, 8, 40, 2, 34, 10, 42}, {48, 16, 56, 24, 50, 18, 58, 26}, {12, 44, 4, 36, 14, 46, 6, 38}, {60, 28, 52, 20, 62, 30, 54, 22},
    {3, 35, 11, 43, 1, 33, 9, 41}, {51, 19, 59, 27, 49, 17, 57, 25}, {15, 47, 7, 39, 13, 45, 5, 37}, {63, 31, 55, 23, 61, 29, 53, 21}};
static u8 tone_byte(int y, int level) { u8 v = 0; for (int x = 0; x < 8; x++) v = (u8)(v << 1 | (BAYER[y & 7][x] < level)); return v; }
static short ridge[MAXPB * 8 + 1];
static void land(int level, int edge) {
    int lo = PH, hi = 0;
    for (int x = 0; x < PW; x++) { if (ridge[x] < 1) ridge[x] = 1; if (ridge[x] < lo) lo = ridge[x]; if (ridge[x] > hi) hi = ridge[x]; }
    for (int y = lo; y < PH; y++) {
        u8 t = tone_byte(y, level), *o = cv + y * PB;
        if (y >= hi) { for (int b = 0; b < PB; b++) o[b] = t; continue; }
        for (int b = 0; b < PB; b++) { u8 m = 0; for (int i = 0; i < 8; i++) m = (u8)(m << 1 | (y >= ridge[b * 8 + i])); o[b] = (u8)((o[b] & ~m) | (t & m)); }
    }
    for (int x = 0; x < PW; x++) { int y = ridge[x], z = x ? ridge[x - 1] : y; dot(x, y - 1, 0); dot(x, y - 2, 0); if (edge || (x & 1)) { dot(x, y, 1); for (int j = z; j != y; j += y > z ? 1 : -1) dot(x, j, 1); } }
}
static void waves(float base, float a, float p, float b, float q) { float s1 = rf(), s2 = rf(), h = (float)PH; for (int x = 0; x < PW; x++) ridge[x] = (short)(h * (base + a * fsin((float)x / p + s1) + b * fsin((float)x / q + s2))); }
static void crags(float base, float amp, int step) {
    int x = 0; float y = base + amp * rs(), up = 1;
    while (x < PW) {
        int n = step / 2 + (int)(ru() % (u32)step); float z = base + up * amp * (0.4f + 0.6f * rf()); up = -up;
        for (int i = 0; i < n && x < PW; i++, x++) ridge[x] = (short)((float)PH * (y + (z - y) * (float)i / (float)n) + (float)(ru() % 3));
        y = z;
    }
}
static void cloud(float x, float y, float r) {
    static const signed char P[6][3] = {{-22, 1, 6}, {-12, -4, 9}, {1, -8, 12}, {14, -3, 9}, {24, 2, 6}, {2, 1, 9}};
    const int bottom = (int)(y + 5 * r), all = PH; PH = bottom;
    for (int g = 1; g >= 0; g--) for (int i = 0; i < 6; i++) disc(x + (float)P[i][0] * r, y + (float)P[i][1] * r, (float)P[i][2] * r + (g ? 1.2f : 0), g);
    PH = all; hs(bottom, (int)(x - 28 * r), (int)(x + 30 * r), 1);
}
static void tree(int x, int y, int h) { for (int j = 0; j < h; j++) { int w = (j * 2 / 3) % (h / 2 + 1) * 2 / 3 + j / 4; hs(y - h + j, x - w, x + w, 1); } }
static void dead_tree(float x, float y, float l, float a, int n) {
    float x1 = x + l * fcos(a), y1 = y - l * fsin(a); bar(x, y, x1, y1, (float)n * 0.9f, 1);
    if (n > 1) { dead_tree(x1, y1, l * 0.72f, a + 0.06f + 0.05f * rf(), n - 1); dead_tree(x1, y1, l * 0.66f, a - 0.05f - 0.07f * rf(), n - 1); }
}
static void sky_begin(int sun) {             /* sun 0: no sun, because the title is shown there */
    static const struct { u8 top, bottom, kind; } S[NPLACE] = {{16, 0, 0}, {10, 2, 1}, {14, 0, 0}, {6, 0, 1}, {34, 4, 2}, {40, 16, 2}};
    int p = place_now, hor = PH * 6 / 10; float w = (float)PW, h = (float)PH; cv = sky;
    for (int y = 0; y < PH; y++) { int l = y < hor ? S[p].top + (S[p].bottom - S[p].top) * y / hor : S[p].bottom; u8 t = tone_byte(y, l), *o = sky + y * PB; for (int b = 0; b < PB; b++) o[b] = t; }
    float x = w * (0.5f + 0.15f * rs()), y = h * (S[p].kind == 0 ? 0.30f : 0.2f), r = h * (S[p].kind == 0 ? 0.15f : S[p].kind == 1 ? 0.06f : 0.11f);
    if (!sun) ; else if (S[p].kind == 0) {
        disc(x, y, r + 6, 0); disc(x, y, r, 1);
        for (int j = (int)(y - r * 0.4f), g = 2; j < (int)(y + r) + 1; j += g + 5 - g / 3, g++) for (int i = 0; i < g; i++) hs(j + i, (int)(x - r) - 1, (int)(x + r) + 1, 0);
    } else if (S[p].kind == 1) {
        disc(x, y, r + 5, 0); disc(x, y, r + 1.3f, 1); disc(x, y, r, 0);
        cloud(w * (0.12f + 0.15f * rf()), h * (0.16f + 0.05f * rf()), h / 260); cloud(w * (0.75f + 0.12f * rf()), h * (0.12f + 0.08f * rf()), h / 200);
    } else {
        for (int i = 0; i < 40; i++) { int sx = (int)(ru() % (u32)PW), sy = (int)(ru() % (u32)(PH * 2 / 5)); disc((float)sx, (float)sy, i % 7 ? 1.1f : 2, 0); }
        disc(x, y, r + 9, 0); for (int j = (int)(y - r - 9); j < (int)(y + r + 10); j++) { float d = (float)j + 0.5f - y, q = (r + 9) * (r + 9) - d * d; if (q > 0) { q = root(q); u8 t = tone_byte(j, S[p].top / 3); for (int i = (int)(x - q); i < (int)(x + q); i++) dot(i, j, t >> (7 - (i & 7)) & 1); } }
        disc(x, y, r, 1); disc(x, y, r - 1.3f, 0);
        disc(x - r * 0.35f, y - r * 0.2f, r * 0.24f, 1); disc(x - r * 0.35f + 1, y - r * 0.2f + 1, r * 0.24f - 0.6f, 0); disc(x + r * 0.3f, y + r * 0.35f, r * 0.16f, 1); disc(x + r * 0.3f + 1, y + r * 0.35f + 1, r * 0.16f - 0.5f, 0);
    }
    cv = fb;
}
static void sky_far(void) {
    float w = (float)PW, h = (float)PH; cv = sky;
    if (place_now == ISLES) {
        for (int x = 0; x < PW; x++) ridge[x] = (short)(h * 0.50f);
        land(0, 1);
        int y0 = (int)(h * 0.50f);
        for (int y = y0 + 3, g = 3; y < PH; y += g, g += (y - y0) / 14 > 2) for (int x = (int)(ru() % 30), n; x < PW; x += n + 6 + (int)(ru() % (u32)(10 + g * 6))) { n = 3 + (int)(ru() % (u32)(4 + g * 2)); hs(y, x, x + n, 1); }
        float x = w * (0.38f + 0.24f * rf()), y = h * 0.50f + 1, k = h / 240;
        bar(x - 13 * k, y - 4 * k, x + 13 * k, y - 4 * k, 8 * k, 1); bar(x, y - 6 * k, x, y - 34 * k, 2 * k, 1);
        for (int i = 0; i < (int)(24 * k); i++) { hs((int)(y - 33 * k) + i, (int)(x + 2 * k), (int)(x + 2 * k + (float)i * 0.6f), 1); hs((int)(y - 30 * k) + i, (int)(x - 2 * k - (float)i * 0.45f), (int)(x - 2 * k), i % 3 == 0); }
    } else if (place_now == PEAKS || place_now == BRIDGE) { crags(0.36f, 0.10f, PW / 11); land(5, 0); }
    else if (place_now == DAM) { crags(0.40f, 0.08f, PW / 9); land(6, 0); }
    else { waves(place_now == SWAMP ? 0.50f : 0.43f, 0.06f, 200, 0.018f, 57); land(place_now == SWAMP ? 24 : 6, 0); }
    cv = fb;
}
static void sky_near(void) {
    float w = (float)PW, h = (float)PH, k = h / 240; cv = sky;
    switch (place_now) {
    case HILLS:
        waves(0.52f, 0.045f, 150, 0.015f, 47); land(14, 1);
        for (int x = (int)(ru() % 20); x < PW; x += 7 + (int)(ru() % 34)) tree(x, ridge[x] + 2, 7 + (int)(ru() % 7));
        { int m = PW * 2 / 5 + (int)(ru() % (u32)(PW / 5)); float x = (float)m, y = (float)ridge[m];
          for (int j = 0; j < (int)(24 * k); j++) hs((int)y + 2 - j, (int)(x - 7 * k + (float)j * 0.13f), (int)(x + 7 * k - (float)j * 0.13f), j > (int)(20 * k) || j % 6 == 0 ? 1 : 0);
          bar(x - 7 * k, y + 2, x - 4 * k, y - 22 * k, 1.4f, 1); bar(x + 7 * k, y + 2, x + 4 * k, y - 22 * k, 1.4f, 1);
          for (int i = 0; i < 4; i++) { float a = 0.09f + 0.25f * (float)i, c = fcos(a), s = fsin(a); bar(x, y - 22 * k, x + 20 * k * c, y - 22 * k - 20 * k * s, 1.5f, 1); bar(x + 7 * k * c - 2 * k * s, y - 22 * k - 7 * k * s - 2 * k * c, x + 19 * k * c - 2 * k * s, y - 22 * k - 19 * k * s - 2 * k * c, 4 * k, 1); } }
        waves(0.61f, 0.04f, 120, 0.012f, 37); land(24, 1); break;
    case DAM: waves(0.53f, 0.05f, 130, 0.02f, 41); land(16, 1); for (int x = (int)(ru() % 9); x < PW; x += 5 + (int)(ru() % 9)) tree(x, ridge[x] + 3, 9 + (int)(ru() % 9)); waves(0.63f, 0.03f, 110, 0.012f, 37); land(26, 1); break;
    case ISLES: { int m = PW / 2 + (int)(ru() % 40) - 20; (void)m; for (int x = 0; x < PW; x++) { float u = ((float)x - w * 0.93f) / (w * 0.16f); ridge[x] = (short)(u * u < 1 ? h * (0.505f - 0.07f * (1 - u * u)) : h * 0.505f); } 
        for (int x = (int)(w * 0.77f); x < PW; x++) if (ridge[x] < (int)(h * 0.5f)) { for (int y = ridge[x]; y < (int)(h * 0.505f); y++) dot(x, y, y == ridge[x] || tone_byte(y, 26) >> (7 - (x & 7)) & 1); }
        float x = w * 0.9f, y = h * 0.44f; for (int j = 0; j < (int)(30 * k); j++) hs((int)y - j, (int)(x - 4 * k + (float)j * 0.05f), (int)(x + 4 * k - (float)j * 0.05f), j / (int)(6 * k + 1) & 1); disc(x, y - 32 * k, 4 * k, 1); disc(x, y - 32 * k, 2 * k, 0); } break;
    case BRIDGE: {
        waves(0.55f, 0.05f, 140, 0.02f, 43); land(16, 1);
        int y = (int)(h * 0.40f), a = (int)(44 * k), t = (int)(5 * k) + 1;
        for (int j = 0; j < t; j++) hs(y + j, 0, PW, j == 0 || j == t - 1);
        for (int x = (int)(ru() % 20); x < PW; x += a) for (int j = 0; j < (int)(h * 0.16f); j++) { float q = (float)(a / 2 - 4), d = q - (float)j; int e = j < (int)q ? (int)(q - root(q * q - d * d)) : 0; hs(y + t + j, x - 4 - e, x + 4 + e, 0); dot(x - 4 - e, y + t + j, 1); dot(x + 4 + e, y + t + j, 1); if (j % 5 == 0) hs(y + t + j, x - 2, x + 2, 1); }
        int x = PW / 3 + (int)(ru() % (u32)(PW / 4)); for (int i = 0; i < 4; i++) { int l = x + i * (int)(23 * k), q = l + (int)(20 * k); for (int j = 1; j < (int)(10 * k); j++) hs(y - 1 - j, l, q, 1); if (i) for (int j = 0; j < 3; j++) for (int m = 0; m < (int)(3 * k); m++) hs(y - (int)(8 * k) + m, l + 3 + j * (int)(6 * k), l + 5 + j * (int)(6 * k), 0); else for (int j = 0; j < (int)(6 * k); j++) hs(y - (int)(10 * k) - j, l + 3, l + 6, 1); }
        for (int i = 0; i < 5; i++) { disc((float)(x + 6 + i * 13), (float)y - (20 + (float)i * 4) * k, (3 + (float)i * 1.5f) * k + 1, 1); disc((float)(x + 6 + i * 13), (float)y - (20 + (float)i * 4) * k, (3 + (float)i * 1.5f) * k, 0); }
        waves(0.66f, 0.03f, 110, 0.012f, 37); land(26, 1); } break;
    case PEAKS: crags(0.50f, 0.12f, PW / 16); land(16, 1); crags(0.66f, 0.09f, PW / 20); land(28, 1); break;
    default:
        for (int i = 0; i < 3; i++) dead_tree(w * (0.14f + 0.33f * (float)i + 0.08f * rs()), h * 0.62f, h * (0.09f + 0.03f * rf()), 0.25f + 0.02f * rs(), 4);
        waves(0.59f, 0.02f, 120, 0.01f, 31); land(12, 0);
        for (int x = 0; x < PW; x += 3 + (int)(ru() % 7)) { int l = 8 + (int)(ru() % 14), y = ridge[x]; for (int j = 0; j < l; j++) dot(x + j / 8, y - j, 1); if (ru() & 256) for (int j = 0; j < 5; j++) hs(y - l - j, x + l / 8, x + l / 8 + 1, 1); }
        break;
    }
    cv = fb;
}
