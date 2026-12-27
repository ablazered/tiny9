#include <stdlib.h>
#include "grid_scene.h"
#include "sheet.h"

static int mat_at(int x, int z, int f) { return 1 + ((((x - 4) % 6 + 6) % 6) * 5 + z * 3 + f * 7) % 4; }

static void two_rooms(scene *s, int direct) {
    memset(s, 0, sizeof *s);
    room(s, 2, 2, 9, 9, 0.0f, 3.0f); room(s, 14, 14, 21, 21, 0.0f, 3.0f);
    mats_hash(s);
    if (direct) { room(s, 11, 14, 13, 21, 0.0f, 3.0f); return; }
    for (int i = 0; i < 3; i++) portal(s, 4 + i, 10, GRID_S, 13, 18 - i, GRID_E, 0);
}
static void cam_from(float *v, const view_pose *base, const tc_vcam *c, int recurse) {
    view_pose p = {c->px, c->pz, c->h, 0.0f, base->tilt_deg};
    cam_make(v, &p, recurse);
    v[CAM_YAW_S] = c->fx; v[CAM_YAW_C] = c->fz;
}
static int differs(const uint8_t *a, const uint8_t *b, uint8_t *mask) { int n = 0; for (int i = 0; i < 96000; i++) { mask[i] = a[i] != b[i]; n += mask[i]; } return n; }

static void test_direct_equal(void) {
    static scene s, d;
    static uint8_t withp[96000], without[96000], direct[96000], mask[96000];
    static const view_pose pose = {5.5f, 8.0f, 1.5f, 10.0f, 6.0f};
    float v[CAM_FIELDS], vd[CAM_FIELDS];
    tc_cam c;
    tc_vcam vc;
    tc_xf m;
    two_rooms(&s, 0); two_rooms(&d, 1);
    cam_make(v, &pose, 2);
    CHECK_EQ(render(&s, v, withp, 0), 96000);
    scene np = s; np.np = 0;
    render(&np, v, without, 0);
    int region = differs(withp, without, mask);
    cam_of(v, &c); tc_vcam_make(&c, &vc);
    tc_grid g = grid_of(&s);
    CHECK(tc_grid_xf(&g, 2, &m));
    tc_vcam_through(&vc, &m, 2);
    cam_from(vd, &pose, &vc, 0);
    render(&d, vd, direct, 0);
    int bad = 0;
    for (int i = 0; i < 96000; i++) bad += mask[i] && withp[i] != direct[i];
    printf("test_grid_portal: portal region %d px, %d differ from the direct view (%.3f %%)\n", region, bad, 100.0 * bad / (region ? region : 1));
    CHECK(region > 8000);
    CHECK(bad * 200 <= region);
}

static void hall(scene *s, int direct) {
    memset(s, 0, sizeof *s);
    int x1 = direct ? 22 : 9;
    for (int z = 1; z <= 6; z++) for (int x = 3; x <= x1 + 1; x++) {
        int open = z >= 2 && z <= 5 && x >= 4 && x <= x1;
        float fl = open && ((x - 4) % 6 == 2) ? 0.3f : 0.0f;
        cell_set(s, x, z, open ? fl : 0.0f, open ? 3.0f : 0.0f);
        for (int f = 0; f < 6; f++) s->mats[(z * N + x) * 6 + f] = (uint8_t)mat_at(x, z, f);
    }
    if (!direct) portal(s, 3, 3, GRID_E, 10, 3, GRID_W, 0);
}
static void test_mirrors(void) {
    static scene s, d;
    static uint8_t r0[96000], r1[96000], r2[96000], r3[96000], direct[96000], m21[96000], m32[96000];
    static const view_pose pose = {5.5f, 3.5f, 1.5f, -90.0f, 4.0f};
    float v[CAM_FIELDS], vd[CAM_FIELDS];
    tc_cam c;
    tc_vcam vc;
    tc_xf m;
    hall(&s, 0); hall(&d, 1);
    for (int r = 0; r < 4; r++) { cam_make(v, &pose, r); v[CAM_NIGHT] = 0.0f; render(&s, v, r == 0 ? r0 : r == 1 ? r1 : r == 2 ? r2 : r3, 0); }
    int n1 = differs(r1, r0, m21), n2 = differs(r2, r1, m21), n3 = differs(r3, r2, m32);
    int fill = 0, ink = 0;
    for (int i = 0; i < 96000; i++) if (r0[i] != r1[i]) { fill++; ink += r0[i]; }
    printf("test_grid_portal: mirrors: level 1 %d px, level 2 %d px, level 3 %d px; fill region %d px of which ink %d\n", n1, n2, n3, fill, ink);
    CHECK(n1 > 5000 && n2 > 500 && n3 > 20);
    CHECK_EQ(ink, fill);
    (void)n2; (void)n3;
    for (int i = 0; i < 96000; i++) m21[i] = r2[i] != r1[i] && r3[i] == r2[i];
    cam_of((cam_make(v, &pose, 2), v), &c); tc_vcam_make(&c, &vc);
    tc_grid g = grid_of(&s);
    CHECK(tc_grid_xf(&g, 0, &m));
    tc_vcam_through(&vc, &m, 0); tc_vcam_through(&vc, &m, 0);
    cam_from(vd, &pose, &vc, 0);
    render(&d, vd, direct, 0);
    int region = 0, bad = 0;
    for (int i = 0; i < 96000; i++) { region += m21[i]; bad += m21[i] && r2[i] != direct[i]; }
    printf("test_grid_portal: mirrors level 2 alone: %d px, %d differ from the direct view\n", region, bad);
    CHECK(region > 300);
    CHECK(bad * 200 <= region);
}

static void test_momentum(void) {
    static scene s;
    memset(&s, 0, sizeof s);
    room(&s, 2, 2, 9, 9, 0.5f, 3.0f); room(&s, 14, 14, 21, 21, 0.0f, 4.0f);
    mats_hash(&s);
    portal(&s, 4, 10, GRID_S, 13, 17, GRID_E, 0);
    portal(&s, 3, 3, GRID_FLOOR, 16, 16, GRID_CEIL, 1);
    portal(&s, 7, 7, GRID_FLOOR, 18, 18, GRID_FLOOR, 2);
    tc_grid g = grid_of(&s);
    float worst = 0.0f, back = 0.0f;
    uint32_t seed = 12345;
    for (int side = 0; side < 6; side++) for (int k = 0; k < 50; k++) {
        float r[3], o[5], q[5], p[3];
        for (int i = 0; i < 3; i++) { seed = seed * 1664525u + 1013904223u; r[i] = (float)(int)(seed >> 16) / 32768.0f - 1.0f; p[i] = r[i] * 5.0f; }
        float chain = (float)side;
        CHECK_EQ(tc_grid_transform(&g, &chain, 1, 0, 1, r[0], r[1], r[2], o), 0);
        float sp0 = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]), sp1 = sqrtf(o[0] * o[0] + o[1] * o[1] + o[2] * o[2]);
        if (fabsf(sp1 - sp0) > worst) worst = fabsf(sp1 - sp0);
        tc_grid_transform(&g, &chain, 1, 0, 0, p[0], p[1], p[2], o);
        tc_grid_transform(&g, &chain, 1, 1, 0, o[0], o[1], o[2], q);
        for (int i = 0; i < 3; i++) if (fabsf(q[i] - p[i]) > back) back = fabsf(q[i] - p[i]);
    }
    printf("test_grid_portal: speed change %.2e, point there and back %.2e\n", worst, back);
    CHECK(worst < 1e-5f && back < 1e-4f);
    float both[2] = {0.0f, 4.0f}, o[5];
    both[0] = 0.0f; both[1] = 3.0f;
    tc_grid_transform(&g, both, 2, 0, 0, 5.5f, 8.0f, 1.0f, o);
    float q[5];
    tc_grid_transform(&g, both, 2, 1, 0, o[0], o[1], o[2], q);
    CHECK(fabsf(q[0] - 5.5f) < 1e-4f && fabsf(q[1] - 8.0f) < 1e-4f && fabsf(q[2] - 1.0f) < 1e-4f);
    float ray[GRID_OUT_FIELDS];
    tc_grid_ray(&g, 4.5f, 8.5f, 1.5f, 0.0f, 1.0f, 0.0f, 100.0f, ray);
    printf("test_grid_portal: ray through the pair: face %.0f distance %.3f crossings %.0f\n", ray[0] - 1.0f, ray[1], ray[7]);
    CHECK(ray[0] == 1.0f + (float)GRID_W || ray[0] == 1.0f + (float)GRID_E);
    CHECK(fabsf(ray[1] - 9.5f) < 1e-3f && ray[7] == 1.0f);
    CHECK(fabsf(ray[10] - 14.0f) < 1e-3f);
}

static void test_cross(void) {
    static scene s;
    static uint8_t before[96000], after[96000], step_a[96000], step_b[96000];
    two_rooms(&s, 0);
    tc_grid g = grid_of(&s);
    float v[CAM_FIELDS], o[5], f[5], chain = 2.0f;
    view_pose p0 = {5.5f, 9.96f, 1.5f, 0.0f, 0.0f}, p1 = {5.5f, 10.04f, 1.5f, 0.0f, 0.0f};
    cam_make(v, &p0, 4); render(&s, v, before, 0);
    cam_make(v, &p1, 4);
    tc_grid_transform(&g, &chain, 1, 0, 0, p1.x, p1.z, p1.h, o);
    tc_grid_transform(&g, &chain, 1, 0, 1, v[CAM_YAW_S], v[CAM_YAW_C], 0.0f, f);
    view_pose pa = {o[0], o[1], o[2], 0.0f, 0.0f};
    cam_make(v, &pa, 4); v[CAM_YAW_S] = f[0]; v[CAM_YAW_C] = f[1];
    render(&s, v, after, 0);
    view_pose q0 = {5.5f, 5.0f, 1.5f, 0.0f, 0.0f}, q1 = {5.5f, 5.08f, 1.5f, 0.0f, 0.0f};
    cam_make(v, &q0, 4); render(&s, v, step_a, 0);
    cam_make(v, &q1, 4); render(&s, v, step_b, 0);
    int across = 0, plain = 0;
    for (int i = 0; i < 96000; i++) { across += before[i] != after[i]; plain += step_a[i] != step_b[i]; }
    printf("test_grid_portal: crossing step changes %d px, an ordinary step %d px\n", across, plain);
    CHECK(across * 4 <= plain * 5 + 1600);
}

static void test_sprite_through(void) {
    static scene s, d;
    static uint8_t seen[96000], direct[96000], hidden[96000];
    static const view_pose pose = {5.5f, 8.0f, 1.5f, 0.0f, 0.0f};
    float v[CAM_FIELDS], vd[CAM_FIELDS], rec[GRID_SPR_FIELDS], o[5], chain = 2.0f;
    tc_cam c;
    tc_vcam vc;
    tc_xf m;
    two_rooms(&s, 0); two_rooms(&d, 1);
    mats_flat(&s, 1, 1, 1); mats_flat(&d, 1, 1, 1);
    tc_sheet_create(1, 16, 16, 8, 8);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) tc_sheet_set(x, y, 7);
    tc_grid g = grid_of(&s);
    cam_make(v, &pose, 2);
    cam_of(v, &c);
    render(&s, v, hidden, 0);
    tc_grid_transform(&g, &chain, 1, 1, 0, 17.5f, 17.5f, 0.0f, o);
    float key = o[3];
    float t[GRID_SPR_FIELDS] = {0.0f, key, 1, 0, 0, 16, 16, o[0], o[1], o[2], 1.0f, 1.8f * o[4], 1.0f, 0.0f};
    memcpy(rec, t, sizeof t);
    tc_gridspr(rec, 1, &c);
    for (int i = 0; i < 96000; i++) seen[i] = (uint8_t)tc_pget(i % 400, i / 400);
    rec[1] = 0.0f;
    render(&s, v, hidden, 0);
    tc_gridspr(rec, 1, &c);
    long hid = count_ink();
    tc_vcam_make(&c, &vc);
    CHECK(tc_grid_xf(&g, 2, &m));
    tc_vcam_through(&vc, &m, 2);
    cam_from(vd, &pose, &vc, 0);
    cam_of(vd, &c);
    render(&d, vd, direct, 0);
    t[1] = 0.0f; t[7] = 17.5f; t[8] = 17.5f; t[9] = 0.0f; t[11] = 1.8f;
    memcpy(rec, t, sizeof t);
    tc_gridspr(rec, 1, &c);
    int a = 0, b = 0, diff = 0;
    for (int i = 0; i < 96000; i++) { int dd = tc_pget(i % 400, i / 400); a += seen[i]; b += dd; diff += seen[i] != dd; }
    printf("test_grid_portal: sprite through the portal %d ink px, direct %d, differ %d, in the wrong frame %ld\n", a, b, diff, hid);
    CHECK(b > 300 && a > 300);
    CHECK(diff * 50 < b);
    CHECK_EQ(hid, 0);
}


static void test_floor_portals(void) {
    static scene s, d, f;
    static uint8_t withp[96000], without[96000], direct[96000], mask[96000], flip[96000];
    static const view_pose pose = {5.5f, 2.2f, 2.0f, 0.0f, 20.0f};
    float v[CAM_FIELDS], vd[CAM_FIELDS];
    tc_cam c;
    tc_vcam vc;
    tc_xf m;
    for (int k = 0; k < 2; k++) {
        scene *w = k ? &d : &s;
        memset(w, 0, sizeof *w);
        room(w, 2, 2, 9, 9, 0.0f, 3.0f); room(w, 14, 14, 21, 21, 0.0f, k ? 20.0f : 3.0f);
        mats_hash(w);
    }
    portal(&s, 5, 5, GRID_FLOOR, 17, 17, GRID_CEIL, 0);
    cam_make(v, &pose, 2);
    CHECK_EQ(render(&s, v, withp, 0), 96000);
    scene np = s; np.np = 0;
    render(&np, v, without, 0);
    int region = differs(withp, without, mask);
    cam_of(v, &c); tc_vcam_make(&c, &vc);
    tc_grid g = grid_of(&s);
    CHECK(tc_grid_xf(&g, 0, &m));
    tc_vcam_through(&vc, &m, 0);
    cam_from(vd, &pose, &vc, 0);
    render(&d, vd, direct, 0);
    int bad = 0;
    for (int i = 0; i < 96000; i++) bad += mask[i] && withp[i] != direct[i];
    printf("test_grid_portal: floor to ceiling: region %d px, %d differ from the direct view\n", region, bad);
    CHECK(region > 1000);
    CHECK(bad * 200 <= region);
    f = s; f.np = 0;
    portal(&f, 5, 5, GRID_FLOOR, 17, 17, GRID_FLOOR, 1);
    CHECK_EQ(render(&f, v, flip, 0), 96000);
    int fr = differs(flip, without, mask);
    printf("test_grid_portal: floor to floor (upside down): region %d px\n", fr);
    CHECK(fr > 1000);
}

void test_grid_portal(void) {
    test_direct_equal();
    test_mirrors();
    test_floor_portals();
    test_momentum();
    test_cross();
    test_sprite_through();
}
