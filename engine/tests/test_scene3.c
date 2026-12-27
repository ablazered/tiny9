#include <math.h>
#include <stdio.h>
#include "test.h"
#include "tc.h"
#include "boards.h"
#include "grid.h"
#include "../core/scene3.c"

int test_failures;
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }
void *tc_host_lease(tc_lease_kind k, size_t bytes) { (void)k; return calloc(1, bytes); }
void tc_host_unlease(void *p, size_t bytes) { (void)bytes; free(p); }
static uint32_t seed = 1;
static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; return seed ^= seed << 5; }
static float frnd(float a, float b) { return a + (b - a) * (float)(rnd() >> 8) / 16777216.0f; }
static const float HERE[4] = {0, 0, 0, 0};

enum { MAXW = 480, MAXH = 320 };
static uint8_t gray[MAXH][MAXW]; static uint16_t deep[MAXH][MAXW];
static void raster(int bg, int half) {
    static uint32_t gb[MAXW * S3_ROWS / 4], zb[MAXW * S3_ROWS / 2]; static zline lb[MAXW / S3_SPAN * S3_ROWS];
    band b = { .g = (uint8_t *)gb, .z = (uint16_t *)zb, .l = lb, .stride = MAXW, .lines = MAXW / S3_SPAN, .x0 = S.cx0 >> half, .x1 = (S.cx1 + half) >> half, .rows = S3_ROWS, .size = 16 << half };
    for (b.row = 0; b.row < tc.h >> half; b.row += S3_ROWS) {
        memset(gb, bg, sizeof gb); memset(lb, 0, sizeof lb); memset(b.far, 0, sizeof b.far); b.stale = 0;
        walk3 w = { 0, 0, 0, 0, cap_tris(tc_board_now()) };
        for (int i; (i = next_tri(&w)) >= 0;) draw_tri(&b, &queue()[i]);
        for (int i = 0; i < MAXW / S3_SPAN * S3_ROWS; i++) if (lb[i].dz != PIXELS3) pixels_of(&lb[i], b.z + i * S3_SPAN);
        for (int y = 0; y < S3_ROWS; y++) { memcpy(gray[b.row + y], b.g + y * MAXW, MAXW); memcpy(deep[b.row + y], b.z + y * MAXW, MAXW * 2); }
    }
}

/* A face thinner than 1/16 pixel can flip when its corners are rounded. The net then has 3 layers there (an odd count, never 2). */
enum { NET = 14 };
static float V[(NET + 1) * (NET + 1) * 3]; static int16_t F[NET * NET * 2][16];
static void net(float cell, float jitter, int upright) {
    for (int j = 0; j <= NET; j++) for (int i = 0; i <= NET; i++) {
        float *v = V + (j * (NET + 1) + i) * 3, a = ((float)i - NET / 2.0f) * cell, b = ((float)j - NET / 2.0f) * cell;
        if (i && j && i < NET && j < NET) { a += frnd(-jitter, jitter) * cell; b += frnd(-jitter, jitter) * cell; }
        v[0] = a; v[1] = upright ? b : 0; v[2] = upright ? 0 : b;
    }
    memset(F, 0, sizeof F);
    for (int j = 0, k = 0; j < NET; j++) for (int i = 0; i < NET; i++) {
        const int a = j * (NET + 1) + i, b = a + 1, c = a + NET + 2, d = a + NET + 1, turn = rnd() & 1;
        const int t[2][3] = {{a, b, turn ? d : c}, {turn ? b : a, c, d}};
        for (int h = 0; h < 2; h++, k++) { for (int q = 0; q < 3; q++) F[k][q] = (int16_t)t[h][q]; F[k][3] = -1; F[k][4] = -1; F[k][5] = TC_FACE3_BOTH | TC_FACE3_ADD; F[k][6] = 1; }
    }
}
static void test_edges(void) {
    long seen = 0, holes = 0, twice = 0, folds = 0;
    for (int round = 0; round < 400; round++) {
        const int upright = round & 1, half = round >> 1 & 1;
        const float cell = round % 5 == 0 ? 0.03f : round % 5 == 1 ? 30.0f : frnd(0.2f, 3.0f), R = cell * NET / 2;
        net(cell, 0.35f, upright);
        tc_view3 c = { frnd(-0.6f, 0.6f) * R, upright ? frnd(-0.6f, 0.6f) * R : frnd(0.05f, 2.0f), 0, frnd(0, 1), frnd(-0.24f, 0.24f), round % 7 ? 0 : frnd(60, 900) };
        if (upright) { c.z = -frnd(0.3f, 0.3f + R); c.yaw = frnd(-0.2f, 0.2f); } else c.z = frnd(-0.6f, 0.6f) * R;
        CHECK_EQ(tc_cam3(&c), 0);
        CHECK(tc_mesh3(V, (NET + 1) * (NET + 1), F[0], NET * NET * 2, 0, NET * NET * 2, HERE) >= 0);
        CHECK_EQ(S.lost, 0);
        raster(0, half);
        for (int y = 0; y < tc.h >> half; y++) for (int x = 0; x < tc.w >> half; x++) {
            const double k = half ? 2 : 1, rx = ((x + 0.5) * k - S.mx) / S.f, ry = (S.my - (y + 0.5) * k) / S.f, ry2 = ry * S.pc + S.ps, rz = S.pc - ry * S.ps;
            const double wx = rx * S.c + rz * S.s, wz = rz * S.c - rx * S.s, t = upright ? (0 - S.pz) / wz : (0 - S.py) / ry2, hx = S.px + wx * t, hy = upright ? S.py + ry2 * t : S.pz + wz * t;
            twice += gray[y][x] == 2; folds += gray[y][x] > 2;
            if (!(t > 0.27) || fabs(hx) > R * 0.98 || fabs(hy) > R * 0.98 || t * (fabs(wx) + fabs(ry2) + fabs(wz)) > R * 40) continue;
            seen++; holes += gray[y][x] == 0;
        }
    }
    printf("edges: %ld pixels seen, %ld holes, %ld drawn twice, %ld in folds\n", seen, holes, twice, folds);
    CHECK(seen > 4000000 && holes == 0 && twice == 0 && folds < seen / 10000);
}

static void test_texture(void) {
    static uint8_t ramp[256 * 256];
    static const float q[12] = {-4, 3, 0, 4, 3, 0, 4, -3, 0, -4, -3, 0};
    double worst_u = 0, worst_d = 0; long n = 0;
    for (int axis = 0; axis < 2; axis++) {
        for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) ramp[y * 256 + x] = (uint8_t)(axis ? y : x);
        CHECK_EQ(tc_tex3(5, 256, 256, ramp, sizeof ramp), 0);
        texs[5].levels = 1;
        int16_t f[16] = {0, 1, 2, 3, 5, TC_FACE3_BOTH, 0, 0, 0, 0, 256, 0, 256, 256, 0, 256};
        for (int round = 0; round < 120; round++) {
            const tc_view3 c = { frnd(-3.5f, 3.5f), frnd(-2.5f, 2.5f), frnd(-6, -0.4f), frnd(-0.2f, 0.2f), frnd(-0.1f, 0.1f), 0 };
            tc_cam3(&c);
            tc_mesh3(q, 4, f, 1, 0, 1, HERE);
            raster(0, 0);
            for (int y = 0; y < tc.h; y++) for (int x = 0; x < tc.w; x++) if (deep[y][x]) {
                const double rx = (x + 0.5 - S.mx) / S.f, ry = (S.my - (y + 0.5)) / S.f, ry2 = ry * S.pc + S.ps, rz = S.pc - ry * S.ps, wx = rx * S.c + rz * S.s, wz = rz * S.c - rx * S.s, t = -S.pz / wz;
                const double want = axis ? (3 - (S.py + ry2 * t)) * 256 / 6 : (S.px + wx * t + 4) * 32, slope = t * 256 / 6 / S.f * 1.5 / fabs(wz);
                if (want < 2 || want > 254 || slope > 1.2) continue;
                const double e = fabs(gray[y][x] + 0.5 - want) - 0.5 - slope * 0.25, d = fabs(deep[y][x] - (1 + 65534.0 * NEAR3 / t));
                n++; if (e > worst_u) worst_u = e; if (d > worst_d) worst_d = d;
            }
        }
    }
    printf("texture: %ld pixels, a texel off by at most %.2f, depth by %.1f\n", n, worst_u, worst_d);
    CHECK(n > 1000000 && worst_u < 0.75);
}

static void heap(int n) {
    static uint8_t tex[64 * 64];
    static float v[600 * 3]; static int16_t f[400][16];
    for (int t = 0; t < 4; t++) { for (int i = 0; i < 64 * 64; i++) tex[i] = (uint8_t)(rnd() % 7 ? (i * (t + 3) ^ i >> 6) & 255 : 0); CHECK_EQ(tc_tex3(t, 64, 16 << (t & 1), tex, sizeof tex), 0); }
    for (int i = 0; i < 600 * 3; i++) v[i] = i % 3 == 2 ? frnd(-1, 9) : frnd(-5, 5);
    memset(f, 0, sizeof f);
    for (int i = 0; i < 400; i++) {
        for (int k = 0; k < 3; k++) f[i][k] = (int16_t)(rnd() % 600);
        f[i][3] = -1; f[i][4] = (int16_t)((int)(rnd() % 5) - 1); f[i][5] = (int16_t)(TC_FACE3_BOTH | (rnd() % 4 ? 0 : TC_FACE3_KEY) | (rnd() % 8 ? 0 : TC_FACE3_ADD)); f[i][6] = (int16_t)(rnd() % 200);
        for (int k = 8; k < 14; k++) f[i][k] = (int16_t)((int)(rnd() % 400) - 200);
    }
    CHECK(tc_mesh3(v, 600, f[0], 400, 0, n, HERE) >= 0);
}
static void test_two_cores(void) {
    static uint8_t one[MAXW / 8 * MAXH];
    const size_t bytes = (size_t)tc.stride * (size_t)tc.h;
    for (int round = 0; round < 60; round++) {
        const uint32_t s = seed = 77u + (uint32_t)round * 13u;
        const int bg = round % 3 ? (int)(rnd() % 256) : -1, scale = 1 + round % 2, cx = (int)(rnd() % 90), cy = (int)(rnd() % 60), cw = tc.w - cx - (int)(rnd() % 80), ch = tc.h - cy - (int)(rnd() % 50);
        for (int parts = 1; parts <= 2; parts++) {
            seed = s;
            tc_clip_reset(); memset(tc.fbp, 0x5A, bytes); tc_clip(cx, cy, cw, ch);
            const tc_view3 c = {0, 0, 0, frnd(-0.05f, 0.05f), 0, 0};
            tc_cam3(&c); heap(400);
            tc_par_set_max(parts);
            CHECK_EQ(tc_draw3(bg, scale), 0);
            if (parts == 1) memcpy(one, tc.fbp, bytes);
        }
        CHECK(memcmp(one, tc.fbp, bytes) == 0);
        long out = 0;
        for (int y = 0; y < tc.h; y++) for (int x = 0; x < tc.w; x++) if (x < cx || y < cy || x >= cx + cw || y >= cy + ch) out += (tc.fbp[y * tc.stride + (x >> 3)] >> (7 - (x & 7)) & 1) != (0x5A >> (7 - (x & 7)) & 1);
        CHECK_EQ(out, 0);
    }
    tc_par_set_max(TC_PAR_MAX); tc_clip_reset();
}

static void test_hidden(void) {
    static const float v[36] = {-9, 9, 8, 9, 9, 8, 9, -9, 8, -9, -9, 8, -1, 1, 4, 1, 1, 4, 1, -1, 4, -1, -1, 4, -1, 1, 6, 1, 1, 6, 1, -1, 6, -1, -1, 6};
    int16_t f[3][16] = {{0, 1, 2, 3, -1, 0, 100}, {4, 5, 6, 7, -1, 0, 200}, {8, 9, 10, 11, -1, TC_FACE3_ADD, 30}};
    const tc_view3 c = {0};
    const int mx = tc.w / 2, my = tc.h / 2, e4 = (int)(S.f / 4) + 3, e6 = (int)(1.1f * (float)tc.w / 2 / 6) - 3;
    for (int order = 0; order < 2; order++) {
        tc_cam3(&c); tc_mesh3(v, 12, f[order], 3, 0, 1, HERE); tc_mesh3(v, 12, f[!order], 3 - !order, 0, 1, HERE); raster(0, 0);
        CHECK_EQ(gray[my][mx], 200); CHECK_EQ(gray[my][mx + (int)(1.1f * (float)tc.w / 8) + 3], 100);
    }
    (void)e4;
    tc_cam3(&c); tc_mesh3(v, 12, f[0], 3, 0, 1, HERE); tc_mesh3(v, 12, f[2], 1, 0, 1, HERE); raster(0, 0);
    CHECK_EQ(gray[my][mx + e6], 130);
    tc_cam3(&c); tc_mesh3(v, 12, f[1], 2, 0, 1, HERE); tc_mesh3(v, 12, f[2], 1, 0, 1, HERE); raster(0, 0);
    CHECK_EQ(gray[my][mx + e6], 200);
    memset(tc.fbp, 0xFF, (size_t)tc.stride * (size_t)tc.h);
    int16_t white[16] = {4, 5, 6, 7, -1, 0, 255};
    tc_cam3(&c); tc_mesh3(v, 12, white, 1, 0, 1, HERE); CHECK_EQ(tc_draw3(-1, 1), 0);
    CHECK(tc_pget(mx, my) == 0 && tc_pget(2, 2) != 0);
    int16_t back[16] = {7, 6, 5, 4, -1, 0, 255};
    tc_cam3(&c); CHECK_EQ(tc_mesh3(v, 12, back, 1, 0, 1, HERE), 0);
}

static long white(int x0, int y0, int x1, int y1) { long n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += !tc_pget(x, y); return n; }
static void sheet_at(float x, float y, float z, int scale) {
    memset(tc.fbp, 0xFF, (size_t)tc.stride * (size_t)tc.h);
    static const float v[12] = {-4, 6, 0, 4, 6, 0, 4, 0, 0, -4, 0, 0};
    const int16_t f[16] = {0, 1, 2, 3, -1, 0, 255};
    const float at[4] = {x, y, z, 0};
    CHECK_EQ(tc_mesh3(v, 4, f, 1, 0, 1, at), 1);
    CHECK_EQ(tc_draw3(-1, scale), 0);
}
static void test_walls(void) {
    enum { N = 12 };
    static float cells[N * N * 2]; static uint8_t mats[N * N * 6];
    static const uint16_t pats[8];
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) cells[(z * N + x) * 2 + 1] = x == 0 || z == 0 || x == N - 1 || z == N - 1 || (x == 6 && z == 5) ? 0.0f : 9.0f;
    memset(mats, 1, sizeof mats);
    float rec[CAM_FIELDS] = {0};
    rec[CAM_EX] = 6.5f; rec[CAM_EZ] = 2.0f; rec[CAM_CELL] = 1.0f; rec[CAM_H] = 1.5f; rec[CAM_YAW_C] = rec[CAM_TILT_C] = 1.0f; rec[CAM_FOCAL] = 200.0f; rec[CAM_CX] = 200.0f; rec[CAM_CY] = 120.0f; rec[CAM_CW] = 2.0f; rec[CAM_NIGHT] = 65535.0f;
    const tc_grid g = { .cells = {(const uint8_t *)cells, sizeof cells}, .mats = {mats, sizeof mats}, .pats = {(const uint8_t *)pats, sizeof pats}, .w = N, .h = N };
    const tc_bytes raw = {(const uint8_t *)rec, sizeof rec};
    const char *why = "";
    tc_cam cam;
    CHECK_EQ(tc_cam_parse(&raw, &cam, &why), 0);
    for (int scale = 1; scale <= 2; scale++) {
        tc_cls(7); CHECK_EQ(tc_gridview(&g, &cam, &why), 0);
        CHECK_EQ(tc_cam3_like(cam.v), 0); sheet_at(6.5f, 0, 7.0f, scale);
        CHECK_EQ(white(168, 60, 232, 160), 0);
        CHECK_EQ(white(44, 60, 164, 160), 120 * 100); CHECK_EQ(white(236, 60, 356, 160), 120 * 100);
        tc_cls(7); CHECK_EQ(tc_gridview(&g, &cam, &why), 0);
        tc_cam3_like(cam.v); sheet_at(6.5f, 0, 4.0f, scale);
        CHECK_EQ(white(44, 60, 356, 160), 312 * 100);
        tc_cls(7);
        tc_cam3_like(cam.v); sheet_at(6.5f, 0, 7.0f, scale);
        CHECK_EQ(white(44, 60, 356, 160), 312 * 100);
    }
    enum { M = 32 };
    static float h[M * M]; static uint8_t mat[M * M];
    for (int i = 0; i < M * M; i++) h[i] = i / M == 10 ? 4.0f : 0.0f;
    memset(mat, 1, sizeof mat);
    rec[CAM_EX] = 16.0f; rec[CAM_EZ] = 2.0f; rec[CAM_CELL] = 5.0f; rec[CAM_H] = 3.0f; rec[CAM_T0] = 1.0f; rec[CAM_YSTEP] = 1.0f; rec[CAM_STEP] = 0.5f; rec[CAM_REL] = 0.02f; rec[CAM_FLAGS] = COL_SOLID;
    CHECK_EQ(tc_cam_parse(&raw, &cam, &why), 0);
    const tc_terrain_in in = { .h = {(const uint8_t *)h, sizeof h}, .mat = {mat, sizeof mat}, .pats = {(const uint8_t *)pats, sizeof pats}, .n = M };
    for (int scale = 1; scale <= 2; scale++) {
        tc_cls(7); CHECK_EQ(tc_terrain(&in, &cam, &why), 0);
        tc_cam3_like(cam.v); sheet_at(80, 0, 70, scale);
        CHECK(white(190, 111, 210, 114) == 60); CHECK_EQ(white(190, 118, 210, 240), 0);
        tc_cls(7); tc_terrain(&in, &cam, &why);
        tc_cam3_like(cam.v); sheet_at(80, 0, 40, scale);
        CHECK_EQ(white(190, 102, 210, 137), 20 * 35);
    }
}

static void test_limits(void) {
    static const float v[12] = {-1, 1, 4, 1, 1, 4, 1, -1, 4, -1, -1, 4};
    int16_t f[16] = {0, 1, 2, 3, -1, 0, 255}, bad[16] = {0, 1, 2, 4, -1};
    const tc_view3 c = {0};
    tc_scene3_reset();
    CHECK_EQ(tc_mesh3(v, 4, f, 1, 0, 1, HERE), -1); CHECK_EQ(tc_draw3(-1, 1), -1);
    tc_cam3(&c);
    CHECK_EQ(tc_mesh3(v, 4, bad, 1, 0, 1, HERE), -1); CHECK_EQ(tc_mesh3(v, 4, f, 1, 1, 5, HERE), 0);
    CHECK_EQ(tc_draw3(256, 1), -1); CHECK_EQ(tc_draw3(0, 3), -1);
    int lost = 0;
    for (int i = 0; i < 1600; i++) CHECK_EQ(tc_mesh3(v, 4, f, 1, 0, 1, HERE), 1);       /* 3200 triangles for a queue of 3000 */
    lost = tc_draw3(0, 1);
    CHECK(lost > 200 && lost < 3200);
    uint8_t t[64] = {0};
    CHECK_EQ(tc_tex3(64, 8, 8, t, 64), -1); CHECK_EQ(tc_tex3(0, 8, 12, t, 96), -1); CHECK_EQ(tc_tex3(0, 8, 8, t, 63), -1); CHECK_EQ(tc_tex3(0, 8, 8, t, 64), 0);
}

int main(void) {
    CHECK_EQ(tc_board_set(tc_catalog_find("esp32s3-headless")), 0);
    tc_set_screen_phys();
    test_limits();
    test_hidden();
    test_walls();
    test_edges();
    test_texture();
    test_two_cores();
    if (test_failures) { printf("test_scene3: %d FAILED\n", test_failures); return 1; }
    printf("test_scene3: all passed\n");
    return 0;
}
