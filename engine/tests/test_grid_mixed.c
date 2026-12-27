#include <math.h>
#include "grid_scene.h"

static const int DXm[4] = {1, 0, -1, 0}, DZm[4] = {0, 1, 0, -1};
static void end_frame(const scene *s, int cx, int cz, int f, int rot, float *n, float *u, float *r, float *c) {
    memset(n, 0, 12); memset(u, 0, 12);
    if (f < 4) { n[0] = (float)DXm[f]; n[1] = (float)DZm[f]; u[2] = 1; c[0] = (float)cx + 0.5f + 0.5f * (float)DXm[f]; c[1] = (float)cz + 0.5f + 0.5f * (float)DZm[f]; c[2] = s->cells[((cz + DZm[f]) * N + cx + DXm[f]) * 2] + 0.5f; }
    else { n[2] = f == 4 ? 1.0f : -1.0f; u[0] = rot % 4 == 0 ? 1.0f : rot % 4 == 2 ? -1.0f : 0.0f; u[1] = rot % 4 == 1 ? 1.0f : rot % 4 == 3 ? -1.0f : 0.0f; c[0] = (float)cx + 0.5f; c[1] = (float)cz + 0.5f; c[2] = s->cells[(cz * N + cx) * 2 + (f - 4)]; }
    r[0] = u[1] * n[2] - u[2] * n[1]; r[1] = u[2] * n[0] - u[0] * n[2]; r[2] = u[0] * n[1] - u[1] * n[0];
}

typedef struct { float R[9], t[3]; } motion;
static motion pair_motion(const scene *s, const pair_spec *p) {
    float nA[3], uA[3], rA[3], cA[3], nB[3], uB[3], rB[3], cB[3];
    motion m;
    end_frame(s, p->ax, p->az, p->fa, p->rot, nA, uA, rA, cA); end_frame(s, p->bx, p->bz, p->fb, p->rot, nB, uB, rB, cB);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) m.R[i * 3 + j] = -nB[i] * nA[j] - rB[i] * rA[j] + uB[i] * uA[j];
    for (int i = 0; i < 3; i++) m.t[i] = cB[i] - (m.R[i * 3] * cA[0] + m.R[i * 3 + 1] * cA[1] + m.R[i * 3 + 2] * cA[2]);
    return m;
}
static void mul(const motion *m, const float *a, float *o, int pt) { for (int i = 0; i < 3; i++) o[i] = m->R[i * 3] * a[0] + m->R[i * 3 + 1] * a[1] + m->R[i * 3 + 2] * a[2] + (pt ? m->t[i] : 0.0f); }

static void reference(const scene *direct, const scene *withp, const pair_spec *p, const float *camv, uint8_t *img, uint8_t *valid) {
    tc_cam c;
    tc_vcam vc;
    tc_grid g = grid_of(direct);
    motion m = pair_motion(withp, p);
    cam_of(camv, &c); tc_vcam_make(&c, &vc);
    float hor = c.v[CAM_CY] - c.v[CAM_FOCAL] * c.v[CAM_TILT_S] / c.v[CAM_TILT_C], nA[3], uA[3], rA[3], cA[3];
    end_frame(withp, p->ax, p->az, p->fa, p->rot, nA, uA, rA, cA);
    for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) {
        float a = ((float)x + 0.5f - c.v[CAM_CX]) / c.v[CAM_FOCAL], mh = (hor - ((float)y + 0.5f)) / c.v[CAM_FOCAL];
        float P[3] = {vc.px, vc.pz, vc.h}, D[3] = {vc.fx + a * vc.rx, vc.fz + a * vc.rz, mh};
        img[y * 400 + x] = valid[y * 400 + x] = 0;
        float dn = D[0] * nA[0] + D[1] * nA[1] + D[2] * nA[2];
        if (!(dn < -1e-6f)) continue;
        float tau = ((cA[0] - P[0]) * nA[0] + (cA[1] - P[1]) * nA[1] + (cA[2] - P[2]) * nA[2]) / dn;
        if (p->fa < 4) { float pl = (p->fa % 2 == 0 ? cA[0] : cA[1]); (void)pl; tau = ((p->fa % 2 == 0 ? cA[0] - P[0] : cA[1] - P[1])) / (p->fa % 2 == 0 ? D[0] : D[1]); }
        else tau = (cA[2] - P[2]) / D[2];
        if (!(tau > 0.0f)) continue;
        float Q[3] = {P[0] + tau * D[0], P[1] + tau * D[1], P[2] + tau * D[2]}, d[3] = {Q[0] - cA[0], Q[1] - cA[1], Q[2] - cA[2]};
        if (p->fa < 4 ? (fabsf(d[p->fa % 2 == 0 ? 1 : 0]) > 0.5f || Q[2] < cA[2] - 0.5f || Q[2] > cA[2] + 0.5f) : (fabsf(d[0]) > 0.5f || fabsf(d[1]) > 0.5f)) continue;
        float Q2[3], D2[3], o[GRID_OUT_FIELDS];
        mul(&m, Q, Q2, 1); mul(&m, D, D2, 0);
        int ex = p->bx + (p->fb < 4 ? DXm[p->fb] : 0), ez = p->bz + (p->fb < 4 ? DZm[p->fb] : 0);
        Q2[0] = fminf(fmaxf(Q2[0], (float)ex), (float)(ex + 1)); Q2[1] = fminf(fmaxf(Q2[1], (float)ez), (float)(ez + 1));
        valid[y * 400 + x] = 1;
        if (tc_grid_ray_from(&g, Q2[0], Q2[1], Q2[2], D2[0], D2[1], D2[2], 1.0e4f, ex, ez, p->fb >= 4 ? p->fb : -1, 0, 0, o)) {
            int face = (int)o[0] - 1;
            img[y * 400 + x] = direct->mats[((int)o[3] * N + (int)o[2]) * 6 + face] == 2;
        }
    }
}

static void check_pair(const char *name, const pair_spec *p, const view_pose *pose, int min_region) {
    static scene with, direct;
    static uint8_t img[96000], plain[96000], ref[96000], valid[96000];
    float v[CAM_FIELDS];
    world(&with, 1, p); world(&direct, 0, p);
    cam_make(v, pose, 1);
    CHECK_EQ(render(&with, v, img, 0), 96000);
    scene np = with; np.np = 0;
    render(&np, v, plain, 0);
    reference(&direct, &with, p, v, ref, valid);
    int region = 0, bad = 0, outside = 0;
    for (int i = 0; i < 96000; i++) {
        region += valid[i];
        if (valid[i]) bad += img[i] != ref[i];
        else outside += img[i] != plain[i];
    }
    int inkn = 0;
    for (int i = 0; i < 96000; i++) inkn += valid[i] && ref[i];
    printf("test_grid_mixed: %s: region %d px (%d ink), %d differ from the per-pixel reference (%.3f %%), %d outside it differ from the picture without the pair\n", name, region, inkn, bad, 100.0 * bad / (region ? region : 1), outside);
    CHECK(region >= min_region);
    CHECK(bad * 200 <= region);
    CHECK_EQ(outside, 0);
}

static void test_pairs(void) {
    static const pair_spec wf = {5, 10, GRID_S, 17, 17, GRID_FLOOR, 0}, wc = {5, 10, GRID_S, 17, 17, GRID_CEIL, 1}, fw = {5, 5, GRID_FLOOR, 13, 18, GRID_E, 2}, cw = {6, 5, GRID_CEIL, 13, 17, GRID_E, 3};
    view_pose a = {5.5f, 5.0f, 1.5f, 0.0f, 0.0f}, b = {5.9f, 4.2f, 1.2f, 12.0f, 6.0f}, c = {5.5f, 3.2f, 1.6f, 0.0f, 35.0f}, d = {6.5f, 3.0f, 1.0f, 0.0f, -30.0f};
    check_pair("wall -> floor", &wf, &a, 1500);
    check_pair("wall -> floor, yawed and tilted", &wf, &b, 1000);
    check_pair("wall -> ceiling (quarter turn)", &wc, &a, 1500);
    check_pair("floor -> wall, seen from above", &fw, &c, 3000);
    check_pair("ceiling -> wall, seen from below", &cw, &d, 800);
}

static void test_gameplay(void) {
    static scene s;
    static const pair_spec p = {5, 10, GRID_S, 17, 17, GRID_FLOOR, 0};
    float o[GRID_OUT_FIELDS], t[5], chain[1] = {0.0f}, back[5], pr[4];
    tc_grid g;
    world(&s, 1, &p);
    g = grid_of(&s);
    CHECK(tc_grid_ray(&g, 5.5f, 5.0f, 0.5f, 0.0f, 1.0f, 0.0f, 100.0f, o));
    printf("test_grid_mixed: ray through the pair: face %d at %.3f after %d crossing, hit (%.3f, %.3f, %.3f) key %.0f\n", (int)o[0] - 1, o[1], (int)o[7], o[4], o[5], o[6], o[8]);
    CHECK_EQ((int)o[0] - 1, GRID_CEIL);
    CHECK_EQ((int)o[7], 1);
    CHECK(fabsf(o[1] - 8.0f) < 1e-3f);
    CHECK(fabsf(o[4] - 17.5f) < 1e-3f && fabsf(o[5] - 17.5f) < 1e-3f && fabsf(o[6] - 3.0f) < 1e-3f);
    CHECK(!tc_grid_ray(&g, 5.5f, 5.0f, 2.2f, 0.0f, 1.0f, 0.0f, 100.0f, o) || (int)o[7] == 0);
    CHECK_EQ(tc_grid_transform(&g, chain, 1, 0, 0, 5.5f, 8.0f, 0.5f, t), 0);
    CHECK_EQ(tc_grid_transform(&g, (float[]){0.0f}, 1, 1, 0, t[0], t[1], t[2], back), 0);
    CHECK(fabsf(back[0] - 5.5f) < 1e-4f && fabsf(back[1] - 8.0f) < 1e-4f && fabsf(back[2] - 0.5f) < 1e-4f);
    CHECK_EQ(tc_grid_transform(&g, chain, 1, 0, 1, 0.0f, 1.0f, 0.0f, t), 0);
    CHECK(fabsf(t[0]) < 1e-5f && fabsf(t[1]) < 1e-5f && fabsf(t[2] - 1.0f) < 1e-5f);
    view_pose pose = {5.5f, 5.0f, 1.5f, 0.0f, 0.0f};
    float v[CAM_FIELDS];
    tc_cam c;
    cam_make(v, &pose, 1); cam_of(v, &c);
    CHECK_EQ(tc_grid_project(&g, &c, chain, 1, 17.5f, 17.5f, 1.5f, pr), 1);
    printf("test_grid_mixed: a point 1.5 m above room B's floor opening appears at (%.1f, %.1f) at depth %.2f\n", pr[0], pr[1], pr[2]);
    CHECK(fabsf(pr[0] - 200.0f) < 0.1f && pr[2] > 5.0f);
}

void test_grid_mixed(void) {
    test_pairs();
    test_gameplay();
}
