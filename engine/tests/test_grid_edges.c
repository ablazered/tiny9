#include <math.h>
#include <stdlib.h>
#include "grid_scene.h"

typedef struct { float x0, z0, h0, x1, z1, h1; } seg;       /* a world segment: grid cells and meters */

static void corridor(scene *s) {
    memset(s, 0, sizeof *s);
    room(s, 5, 2, 7, 17, 0.0f, 3.0f);
    mats_flat(s, 1, 1, 1);
}
static float seg_dist(float px, float py, float ax, float ay, float bx, float by) {
    float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, t = l2 > 0.0f ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0.0f;
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    float cx = ax + t * dx - px, cy = ay + t * dy - py;
    return sqrtf(cx * cx + cy * cy);
}
typedef struct { float x[64], y[64]; int n; } line;
static line project(const tc_cam *c, const tc_vcam *vc, seg s) {
    line l = {{0}, {0}, 0};
    for (int i = 0; i < 64; i++) {
        float f = (float)i / 63.0f, sx, sy, d;
        if (!tc_vcam_project(c, vc, s.x0 + f * (s.x1 - s.x0), s.z0 + f * (s.z1 - s.z0), s.h0 + f * (s.h1 - s.h0), &sx, &sy, &d) || d < 0.3f) continue;
        l.x[l.n] = sx; l.y[l.n++] = sy;
    }
    return l;
}
static float to_ink(const uint8_t *img, float sx, float sy) {
    float best = 99.0f;
    for (int y = (int)sy - 3; y <= (int)sy + 3; y++) for (int x = (int)sx - 3; x <= (int)sx + 3; x++)
        if (x >= 0 && x < 400 && y >= 0 && y < 240 && img[y * 400 + x]) { float dx = (float)x + 0.5f - sx, dy = (float)y + 0.5f - sy, d = sqrtf(dx * dx + dy * dy); if (d < best) best = d; }
    return best;
}

static void test_corridor(void) {
    static scene s;
    static uint8_t img[96000];
    static const view_pose poses[3] = {{6.5f, 3.0f, 1.5f, 0.0f, 0.0f}, {6.0f, 3.0f, 1.2f, 8.0f, 5.0f}, {7.0f, 4.0f, 1.8f, -6.0f, -4.0f}};
    seg edges[8] = {{5, 2, 0, 5, 18, 0}, {8, 2, 0, 8, 18, 0}, {5, 2, 3, 5, 18, 3}, {8, 2, 3, 8, 18, 3}, {5, 18, 0, 8, 18, 0}, {5, 18, 3, 8, 18, 3}, {5, 18, 0, 5, 18, 3}, {8, 18, 0, 8, 18, 3}};
    corridor(&s);
    for (int p = 0; p < 3; p++) {
        float v[CAM_FIELDS];
        tc_cam c;
        tc_vcam vc;
        cam_make(v, &poses[p], 0);
        v[CAM_FLAGS] = (float)COL_EDGES;
        render(&s, v, img, 0);
        cam_of(v, &c); tc_vcam_make(&c, &vc);
        line ls[8];
        int found = 0, total = 0, stray = 0, ink = 0;
        float worst = 0.0f;
        for (int e = 0; e < 8; e++) {
            ls[e] = project(&c, &vc, edges[e]);
            for (int i = 0; i < ls[e].n; i++) { if (ls[e].x[i] < 2 || ls[e].x[i] > 397 || ls[e].y[i] < 2 || ls[e].y[i] > 237) continue; float d = to_ink(img, ls[e].x[i], ls[e].y[i]); total++; found += d <= 1.5f; if (d > worst) worst = d; }
        }
        for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) if (img[y * 400 + x]) {
            float best = 99.0f;
            ink++;
            for (int e = 0; e < 8; e++) for (int i = 0; i + 1 < ls[e].n; i++) { float d = seg_dist((float)x + 0.5f, (float)y + 0.5f, ls[e].x[i], ls[e].y[i], ls[e].x[i + 1], ls[e].y[i + 1]); if (d < best) best = d; }
            stray += best > 1.2f;
            if (getenv("EDGE_DEBUG") && best > 1.2f) printf("  stray %d,%d  d=%.2f\n", x, y, best);
        }
        printf("test_grid_edges: corridor pose %d: %d ink px, %d of %d line points have ink within 1.5 px (worst %.2f), %d ink px farther than 1.2 px from every edge\n", p, ink, found, total, worst, stray);
        CHECK(ink > 500);
        CHECK(found * 100 >= total * 97);
        CHECK(stray * 100 <= ink);
    }
}

static void test_rims(void) {
    static scene s;
    static uint8_t img[96000];
    float v[CAM_FIELDS];
    tc_cam c;
    tc_vcam vc;
    memset(&s, 0, sizeof s);
    room(&s, 2, 2, 15, 15, 0.0f, 3.0f); room(&s, 6, 6, 8, 8, 1.0f, 3.0f);
    room(&s, 14, 14, 21, 21, 0.0f, 3.0f);
    mats_flat(&s, 1, 1, 1);
    for (int i = 0; i < 2; i++) portal(&s, 4 + i, 16, GRID_S, 10 + i, 13, GRID_N, 0);
    s.np = 0;
    view_pose pose = {7.0f, 3.0f, 1.5f, 0.0f, 0.0f};
    cam_make(v, &pose, 0); v[CAM_FLAGS] = (float)COL_EDGES;
    render(&s, v, img, 0);
    cam_of(v, &c); tc_vcam_make(&c, &vc);
    seg top = {6, 6, 1, 9, 6, 1}, side = {6, 6, 0, 6, 6, 1}, back = {6, 9, 1, 9, 9, 1};
    int miss = 0, tot = 0;
    seg all[3] = {top, side, back};
    for (int k = 0; k < 3; k++) { line l = project(&c, &vc, all[k]); for (int i = 0; i < l.n; i++) { if (l.x[i] < 2 || l.x[i] > 397 || l.y[i] < 2 || l.y[i] > 237) continue; tot++; miss += to_ink(img, l.x[i], l.y[i]) > 1.5f; } }
    printf("test_grid_edges: platform: front edge, left corner and back edge: %d of %d points without ink within 1.5 px\n", miss, tot);
    CHECK(tot > 60 && miss * 100 <= tot * 3);
    int mid = 0;
    for (int y = 40; y < 90; y++) mid += img[y * 400 + 200];
    CHECK_EQ(mid, 0);
}

static void test_portal_rim(void) {
    static scene s;
    static uint8_t img[96000];
    float v[CAM_FIELDS];
    tc_cam c;
    tc_vcam vc;
    memset(&s, 0, sizeof s);
    room(&s, 2, 2, 9, 9, 0.0f, 3.0f); room(&s, 14, 14, 21, 21, 0.0f, 3.0f);
    mats_flat(&s, 1, 1, 1);
    for (int i = 0; i < 3; i++) portal(&s, 4 + i, 10, GRID_S, 13, 18 - i, GRID_E, 0);
    view_pose pose = {5.5f, 4.0f, 1.5f, 10.0f, 0.0f};
    cam_make(v, &pose, 2); v[CAM_FLAGS] = (float)COL_EDGES;
    render(&s, v, img, 0);
    cam_of(v, &c); tc_vcam_make(&c, &vc);
    seg l = {4, 10, 0, 4, 10, 3}, r = {7, 10, 0, 7, 10, 3};
    int miss = 0, tot = 0;
    seg both[2] = {l, r};
    for (int k = 0; k < 2; k++) { line ln = project(&c, &vc, both[k]); for (int i = 0; i < ln.n; i++) { if (ln.x[i] < 2 || ln.x[i] > 397 || ln.y[i] < 2 || ln.y[i] > 237) continue; tot++; miss += to_ink(img, ln.x[i], ln.y[i]) > 1.5f; } }
    printf("test_grid_edges: portal rim: %d of %d points of the two vertical sides without ink within 1.5 px\n", miss, tot);
    CHECK(tot > 40 && miss * 100 <= tot * 3);
}

static void test_steady(void) {
    static scene s;
    static uint8_t a[96000], b[96000], c3[96000];
    corridor(&s);
    long flick = 0, ink = 0, changed = 0;
    for (int k = 0; k < 60; k++) {
        float v[CAM_FIELDS];
        uint8_t *img[3] = {a, b, c3};
        for (int j = 0; j < 3; j++) {
            view_pose p = {6.0f + 0.004f * (float)(k + j), 3.0f + 0.05f * (float)(k + j), 1.5f, 3.0f, 2.0f};
            cam_make(v, &p, 0); v[CAM_FLAGS] = (float)COL_EDGES;
            render(&s, v, img[j], 0);
        }
        for (int i = 0; i < 96000; i++) { flick += a[i] && c3[i] && !b[i]; ink += b[i]; changed += a[i] != b[i]; }
    }
    printf("test_grid_edges: walk of 60 x 3 frames of 5 cm: flicker %.2f %% of the ink, change a frame %.1f %%\n", 100.0 * (double)flick / (double)ink, 100.0 * (double)changed / (double)ink);
    CHECK(flick * 100 <= ink * 4);
}

void test_grid_edges(void) {
    test_corridor();
    test_rims();
    test_portal_rim();
    test_steady();
}
