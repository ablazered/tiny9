#include <stdlib.h>
#include "wolf_scene.h"
#include "gfx_cost.h"

typedef struct { float x, z, yaw; } wpose;
static const char *why;

static int draw(const wolf *w, const float *v, int panels, uint8_t *snap, uint32_t *units) {
    tc_cam c;
    tc_bytes raw = {(const uint8_t *)v, sizeof(float) * CAM_FIELDS};
    tc_grid g = wolf_grid(w, panels);
    tc_set_scale(1); tc_color(1); tc_dither(16); tc_drawmode(0); tc_clip_reset(); tc_camera(0, 0); tc_cls(0);
    tc_cam_parse(&raw, &c, &why);
    uint32_t u0 = tc_chip_acc.pixels;
    int r = tc_gridview(&g, &c, &why);
    if (units) *units = tc_chip_acc.pixels - u0;
    if (snap) for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) snap[y * 400 + x] = (uint8_t)tc_pget(x, y);
    return r;
}
static int mod64(int a) { int m = a % 64; return m < 0 ? m + 64 : m; }
static int ref_texel(int mat, int face, float u, float h) {
    int tx = mod64((int)floorf(u * 64.0f)), tile = mat - 1 >= W_TILES ? W_TILES - 1 : mat - 1;
    if (face == GRID_N || face == GRID_W) tx = 63 - tx;
    return tex_ink(tile, tx, 63 - mod64((int)floorf(h * 64.0f)));
}
typedef struct { float px, pz, h, dx, dz, dh; } ray;
static ray pixel_ray(const tc_cam *c, int x, int y, int cw) {
    tc_vcam vc;
    tc_vcam_make(c, &vc);
    float a = ((float)(x / cw * cw) + 0.5f * (float)cw - c->v[CAM_CX]) / c->v[CAM_FOCAL], mh = (c->v[CAM_CY] - ((float)y + 0.5f)) / c->v[CAM_FOCAL];
    return (ray){vc.px, vc.pz, vc.h, vc.fx + a * vc.rx, vc.fz + a * vc.rz, mh};
}
static int cam_parse(const float *v, tc_cam *c) { tc_bytes raw = {(const uint8_t *)v, sizeof(float) * CAM_FIELDS}; return tc_cam_parse(&raw, c, &why); }

static void check_bitmaps(const wolf *w) {
    static uint8_t snap[96000];
    static const wpose poses[] = {{11.3f, 12.4f, 12.0f}, {11.3f, 12.4f, 101.0f}, {11.3f, 12.4f, 190.0f}, {11.3f, 12.4f, 281.0f}, {35.7f, 29.2f, 47.0f}, {52.4f, 51.1f, 222.0f}};
    long seen = 0, bad = 0;
    for (int p = 0; p < 6; p++) {
        float v[CAM_FIELDS];
        tc_cam c;
        wolf_cam(v, poses[p].x, poses[p].z, poses[p].yaw, 1, 0);
        v[CAM_FLAGS] = 0.0f;
        CHECK_EQ(draw(w, v, 0, snap, NULL), 0);
        cam_parse(v, &c);
        tc_grid g = wolf_grid(w, 0);
        for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) {
            ray r = pixel_ray(&c, x, y, 1);
            float o[GRID_OUT_FIELDS];
            if (!tc_grid_ray(&g, r.px, r.pz, r.h, r.dx, r.dz, r.dh, 1.0e4f, o) || (int)o[0] - 1 >= 4) continue;
            int face = (int)o[0] - 1, mat = w->mats[((int)o[3] * WN + (int)o[2]) * 6 + face];
            seen++; bad += ref_texel(mat, face, o[9], o[6]) != snap[y * 400 + x];
        }
    }
    printf("test_grid_wall: bitmap walls, 6 views: %ld wall pixels, %ld differ from the per-pixel rays\n", seen, bad);
    CHECK(seen > 80000 && bad * 500 <= seen);
}

typedef struct { int axis; float offset, slide; wpose pose; } panel_case;
static void check_panel(const wolf *base, const panel_case *k, long *covered_out) {
    static uint8_t with[96000], without[96000];
    static wolf w;
    w = *base;
    w.npanels = 0;
    const int cx = k->axis ? 8 + 3 : 8, cz = k->axis ? 8 : 8 + 3;
    wolf_panel(&w, cx, cz, k->axis, k->offset, k->slide, 3, 4);
    float v[CAM_FIELDS];
    tc_cam c;
    wolf_cam(v, k->pose.x, k->pose.z, k->pose.yaw, 1, 0);
    CHECK_EQ(draw(&w, v, 1, with, NULL), 0);
    CHECK_EQ(draw(&w, v, 0, without, NULL), 0);
    cam_parse(v, &c);
    tc_grid g = wolf_grid(&w, 0), gp = wolf_grid(&w, 1);
    CHECK_EQ(tc_grid_ray_panels(&gp, &why), 0);
    long covered = 0, bad = 0, ray_bad = 0;
    for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) {
        ray r = pixel_ray(&c, x, y, 1);
        float o[GRID_OUT_FIELDS], op[GRID_OUT_FIELDS], d = k->axis ? r.dz : r.dx, p0 = k->axis ? r.pz : r.px, plane = (float)(k->axis ? cz : cx) + k->offset;
        int expect = without[y * 400 + x];
        tc_grid_ray(&g, r.px, r.pz, r.h, r.dx, r.dz, r.dh, 1.0e4f, o);
        tc_grid_ray(&gp, r.px, r.pz, r.h, r.dx, r.dz, r.dh, 1.0e4f, op);
        float tp = d != 0.0f ? (plane - p0) / d : -1.0f, lat = (k->axis ? r.px + tp * r.dx : r.pz + tp * r.dz) - (float)(k->axis ? cx : cz), hh = r.h + tp * r.dh;
        if (tp > 0.0f && tp < o[1] && lat >= 0.0f && lat <= 1.0f && lat - k->slide >= 0.0f && lat - k->slide < 1.0f && hh >= 0.0f && hh <= 1.0f) {
            int face = k->axis ? (d > 0.0f ? GRID_S : GRID_N) : (d > 0.0f ? GRID_W : GRID_E);
            expect = ref_texel(d > 0.0f ? 3 : 4, face, lat - k->slide, hh);
            covered++;
            ray_bad += (int)op[0] - 1 != face || (int)op[2] != cx || (int)op[3] != cz || fabsf(op[1] - tp) > 1.0e-3f || fabsf(op[9] - (lat - k->slide)) > 1.0e-3f;
        } else ray_bad += op[0] != o[0] || op[1] != o[1] || op[2] != o[2] || op[3] != o[3];
        bad += expect != with[y * 400 + x];
    }
    printf("test_grid_wall: panel axis %d offset %.2f slide %+.2f: %ld pixels of the panel, %ld differ from the per-pixel reference, %ld rays with panels differ\n", k->axis, k->offset, k->slide, covered, bad, ray_bad);
    CHECK(ray_bad * 1000 <= covered + 1000);
    CHECK(bad * 500 <= 96000 && bad * 100 <= covered + 100);
    *covered_out = covered;
}

static void check_panels(const wolf *w) {
    static const panel_case cases[] = {
        {0, 0.5f, 0.0f, {5.3f, 11.5f, 90.0f}}, {0, 0.5f, 0.4f, {5.3f, 11.2f, 80.0f}}, {0, 0.5f, -0.3f, {5.3f, 11.8f, 100.0f}}, {0, 0.25f, 0.0f, {11.6f, 11.5f, 270.0f}}, {0, 0.9f, 0.7f, {4.1f, 10.4f, 75.0f}},
        {1, 0.5f, 0.0f, {11.5f, 5.3f, 0.0f}}, {1, 0.5f, 0.5f, {11.1f, 5.3f, 8.0f}}, {1, 0.1f, 0.0f, {11.5f, 12.6f, 180.0f}}, {1, 0.5f, -0.45f, {10.2f, 4.0f, 350.0f}},
    };
    long covered, first = 0, half = 0, gone = 0;
    for (int i = 0; i < (int)(sizeof cases / sizeof cases[0]); i++) { check_panel(w, &cases[i], &covered); if (i == 0) first = covered; if (i == 1) half = covered; CHECK(covered > 500); }
    CHECK(half < first);
    panel_case away = {0, 0.5f, 1.0f, {5.3f, 11.5f, 90.0f}};
    check_panel(w, &away, &gone);
    CHECK_EQ(gone, 0);
}

static void check_flat(const wolf *w) {
    static uint8_t snap[96000];
    long planes = 0, bad = 0;
    uint32_t flat_units = 0, world_units = 0;
    for (int cw = 1; cw <= 4; cw *= 4) {
        float v[CAM_FIELDS];
        tc_cam c;
        wolf_cam(v, 12.3f, 13.1f, 33.0f, 1, 1);
        v[CAM_CW] = (float)cw;
        CHECK_EQ(draw(w, v, 0, snap, &flat_units), 0);
        cam_parse(v, &c);
        tc_grid g = wolf_grid(w, 0);
        for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) {
            ray r = pixel_ray(&c, x, y, cw);
            float o[GRID_OUT_FIELDS];
            if (!tc_grid_ray(&g, r.px, r.pz, r.h, r.dx, r.dz, r.dh, 1.0e4f, o) || (int)o[0] - 1 < 4) continue;
            int face = (int)o[0] - 1, pat = w->pats[(w->mats[((int)o[3] * WN + (int)o[2]) * 6 + face] - 1) * 4];
            int ink = ((pat >> (15 - ((y & 3) * 4 + (x & 3)))) & 1) == 0;
            planes++; bad += ink != snap[y * 400 + x];
        }
    }
    float v[CAM_FIELDS];
    wolf_cam(v, 12.3f, 13.1f, 33.0f, 1, 0);
    CHECK_EQ(draw(w, v, 0, NULL, &world_units), 0);
    printf("test_grid_wall: COL_FLAT, cw 1 and 4: %ld floor and ceiling pixels, %ld differ; the frame costs %u units flat, %u with the world's floor\n", planes, bad, (unsigned)flat_units, (unsigned)world_units);
    CHECK(planes > 50000 && bad * 500 <= planes);
    CHECK(flat_units * 4 < world_units);
}

static void check_seen(const wolf *w) {
    static const wpose poses[] = {{11.3f, 12.4f, 12.0f}, {35.7f, 29.2f, 47.0f}, {52.4f, 51.1f, 222.0f}, {12.5f, 12.5f, 90.0f}};
    for (int p = 0; p < 4; p++) {
        static uint8_t want[WN * WN];
        static wolf m;
        float v[CAM_FIELDS];
        tc_cam c;
        m = *w;
        m.npanels = 0;
        memset(m.seen, 0, sizeof m.seen); memset(want, 0, sizeof want);
        wolf_cam(v, poses[p].x, poses[p].z, poses[p].yaw, 1, 1);
        CHECK_EQ(draw(&m, v, 0, NULL, NULL), 0);
        cam_parse(v, &c);
        for (int x = 0; x < 400; x++) {
            ray r = pixel_ray(&c, x, 120, 1);
            int cx = (int)floorf(r.px), cz = (int)floorf(r.pz);
            for (int step = 0; step < 200 && cx >= 0 && cz >= 0 && cx < WN && cz < WN; step++) {
                want[cz * WN + cx] = 1;
                if (m.cells[(cz * WN + cx) * 2 + 1] <= m.cells[(cz * WN + cx) * 2]) break;
                float tx = r.dx > 0.0f ? ((float)(cx + 1) - r.px) / r.dx : r.dx < 0.0f ? ((float)cx - r.px) / r.dx : 3.0e38f;
                float tz = r.dz > 0.0f ? ((float)(cz + 1) - r.pz) / r.dz : r.dz < 0.0f ? ((float)cz - r.pz) / r.dz : 3.0e38f;
                if (tx < tz) cx += r.dx > 0.0f ? 1 : -1; else cz += r.dz > 0.0f ? 1 : -1;
            }
        }
        int cells = 0, bad = 0;
        for (int i = 0; i < WN * WN; i++) { cells += want[i]; bad += (want[i] != 0) != (m.seen[i] != 0); }
        printf("test_grid_wall: seen from pose %d: %d cells entered by the rays, %d differ\n", p, cells, bad);
        CHECK(cells > 30 && bad == 0);
        memset(m.seen, 0, sizeof m.seen);
        v[CAM_CW] = 0.0f;
        CHECK_EQ(draw(&m, v, 0, NULL, NULL), 0);
        bad = 0;
        for (int i = 0; i < WN * WN; i++) bad += (want[i] != 0) != (m.seen[i] != 0);
        CHECK_EQ(bad, 0);
    }
}

static void check_errors(const wolf *w) {
    static wolf m;
    float v[CAM_FIELDS];
    tc_cam c;
    tc_grid g;
    m = *w;
    wolf_cam(v, 12.3f, 13.1f, 33.0f, 1, 0);
    cam_parse(v, &c);
    g = wolf_grid(&m, 0); g.tex.len = 100;
    CHECK(tc_gridview(&g, &c, &why) != 0 && strstr(why, "tex must hold"));
    g = wolf_grid(&m, 0); g.nseen = 100;
    CHECK(tc_gridview(&g, &c, &why) != 0 && strstr(why, "seen must be"));
    v[CAM_TEXW] = 300.0f; cam_parse(v, &c); g = wolf_grid(&m, 0);
    CHECK(tc_gridview(&g, &c, &why) != 0 && strstr(why, "texw and texh"));
    wolf_cam(v, 12.3f, 13.1f, 33.0f, 1, 0); cam_parse(v, &c);
    m.npanels = 0; wolf_panel(&m, 8, 11, 0, 0.5f, 0.0f, 1, 1); wolf_panel(&m, 8, 11, 1, 0.5f, 0.0f, 1, 1);
    g = wolf_grid(&m, 1);
    CHECK(tc_gridview(&g, &c, &why) != 0 && strstr(why, "two panels"));
    m.npanels = 0; wolf_panel(&m, 99, 11, 0, 0.5f, 0.0f, 1, 1);
    g = wolf_grid(&m, 1);
    CHECK(tc_gridview(&g, &c, &why) != 0 && strstr(why, "outside the grid"));
    m.npanels = 0; wolf_panel(&m, 8, 11, 0, 0.5f, 1.5f, 1, 1);
    g = wolf_grid(&m, 1);
    CHECK(tc_gridview(&g, &c, &why) != 0 && strstr(why, "slide"));
    m.npanels = 0; wolf_panel(&m, 8, 11, 0, 0.5f, 0.0f, 1, 1); m.panels[7] = 1.0f;
    g = wolf_grid(&m, 1);
    CHECK(tc_gridview(&g, &c, &why) != 0 && strstr(why, "field 7"));
    CHECK(tc_grid_ray_panels(&g, &why) != 0 && strstr(why, "field 7"));
    g = wolf_grid(&m, 0); g.cells.len += 8;
    CHECK(tc_gridview(&g, &c, &why) != 0 && strstr(why, "exactly"));
    g = wolf_grid(&m, 0); g.mats.len += 1;
    CHECK(tc_gridview(&g, &c, &why) != 0 && strstr(why, "exactly"));
}

static void check_long(void) {
    static float cells[1024 * 2];
    static uint8_t mats[1024 * 6];
    static const uint16_t pats[8] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0, 0, 0, 0};
    extern uint32_t tc_gv_painted;
    tc_cam c;
    float v[CAM_FIELDS];
    for (int x = 0; x < 1024; x++) { cells[x * 2] = 0.0f; cells[x * 2 + 1] = 1000.0f; }
    memset(mats, 1, sizeof mats);
    cells[800 * 2 + 1] = 0.0f; mats[800 * 6 + GRID_W] = 2;
    wolf_cam(v, 0.5f, 0.5f, 90.0f, 0, 0);
    v[CAM_CX] = 200.5f;
    cam_parse(v, &c);
    tc_grid g = {{(const uint8_t *)cells, sizeof cells}, {mats, sizeof mats}, {(const uint8_t *)pats, sizeof pats}, {NULL, 0}, 1024, 1, {NULL, 0}, {NULL, 0}, NULL, 0, NULL};
    tc_set_scale(1); tc_color(1); tc_dither(16); tc_drawmode(0); tc_clip_reset(); tc_camera(0, 0); tc_cls(0);
    tc_gv_painted = 0;
    CHECK_EQ(tc_gridview(&g, &c, &why), 0);
    printf("test_grid_wall: 1024 x 1 cells, ceiling 1000 m: %u of 96000 pixels painted\n", (unsigned)tc_gv_painted);
    CHECK_EQ(tc_gv_painted, 96000);
    CHECK_EQ(tc_pget(200, 100), 1);
    float *big = calloc((size_t)1024 * 1024 * 2, sizeof(float));
    uint8_t *bm = calloc((size_t)1024 * 1024 * 6, 1);
    CHECK(big && bm);
    if (!big || !bm) { free(big); free(bm); return; }
    for (int i = 0; i < 1024 * 1024; i++) big[i * 2 + 1] = 1000.0f;
    big[(1023 * 1024 + 1023) * 2 + 1] = 0.0f;
    g = (tc_grid){{(const uint8_t *)big, (size_t)1024 * 1024 * 8}, {bm, (size_t)1024 * 1024 * 6}, {NULL, 0}, {NULL, 0}, 1024, 1024, {NULL, 0}, {NULL, 0}, NULL, 0, NULL};
    float o[GRID_OUT_FIELDS];
    int hit = tc_grid_ray(&g, 0.5f, 0.5f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0e6f, o);
    printf("test_grid_wall: 1024 x 1024 cells, a ray along the diagonal: hit %d, cell %d %d\n", hit, (int)o[2], (int)o[3]);
    CHECK(hit && (int)o[2] == 1023 && (int)o[3] == 1023);
    free(big); free(bm);
}

static uint32_t fnv(const uint8_t *p, int n) { uint32_t h = 2166136261u; for (int i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u; return h; }

static void check_frame(const wolf *w) {
    double sum = 0, worst = 0, worst2 = 0;
    uint32_t hash = 2166136261u;
    for (int i = 0; i < 40; i++) {
        float v[CAM_FIELDS];
        static uint8_t snap[96000];
        uint32_t units;
        wolf_cam(v, 8.0f * (float)(i % 7) + 4.5f + 0.9f * sinf((float)i), 8.0f * (float)((i / 7) % 6) + 4.5f + 0.9f * cosf((float)i * 1.7f), 20.0f + 13.0f * (float)i, 1, 1);
        for (int parts = 2; parts >= 1; parts--) {
            tc_par_set_max(parts);
            CHECK_EQ(draw(w, v, 1, snap, &units), 0);
            double ms = (double)units * (double)tc_chip_coeff_ns(TC_CHIP_PIXEL) / 1.0e6;
            if (parts == 1) { sum += ms; if (ms > worst) worst = ms; } else if (ms > worst2) worst2 = ms;
        }
        if (i == 3 || i == 10 || i == 20) hash = (hash ^ fnv(snap, 96000)) * 16777619u;
    }
    tc_par_set_max(TC_PAR_MAX);
    printf("test_grid_wall: Wolf frame, 400 x 240, 64 x 64 cells, 106 bitmaps, doors, flat floor: mean %.2f ms, worst %.2f ms on one core (%.2f ms on two), the 33.3 ms period; golden hash of 3 views %08x\n", sum / 40, worst, worst2, (unsigned)hash);
    CHECK(worst2 < 33.3);
    CHECK_EQ(hash, 0x16051D85u);
}

void test_grid_wall(void) {
    static wolf w;
    wolf_level(&w);
    tc_set_scale(1);
    check_bitmaps(&w);
    check_panels(&w);
    check_flat(&w);
    check_seen(&w);
    check_errors(&w);
    check_long();
    check_frame(&w);
}
