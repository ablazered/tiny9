#include "grid_scene.h"

static void reference(const scene *s, const float *camv, uint8_t *img) {
    tc_cam c;
    tc_vcam vc;
    tc_grid g = grid_of(s);
    cam_of(camv, &c); tc_vcam_make(&c, &vc);
    float hor = c.v[CAM_CY] - c.v[CAM_FOCAL] * c.v[CAM_TILT_S] / c.v[CAM_TILT_C], o[GRID_OUT_FIELDS];
    for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) {
        float a = ((float)x + 0.5f - c.v[CAM_CX]) / c.v[CAM_FOCAL], mh = (hor - ((float)y + 0.5f)) / c.v[CAM_FOCAL];
        img[y * 400 + x] = 0;
        if (tc_grid_ray(&g, vc.px, vc.pz, vc.h, vc.fx + a * vc.rx, vc.fz + a * vc.rz, mh, 1.0e4f, o)) img[y * 400 + x] = s->mats[((int)o[3] * N + (int)o[2]) * 6 + (int)o[0] - 1] == 2;
    }
}

typedef struct { int oval; float box[2][4]; } shape;
static void world_shaped(scene *s, const pair_spec *p, const shape *sh) {
    world(s, 1, p);
    if (!sh) return;
    portal_oval(s, sh->oval);
    for (int e = 0; e < 2; e++) portal_box(s, e, sh->box[e][0], sh->box[e][1], sh->box[e][2], sh->box[e][3]);
}

static void check_case(const char *name, const pair_spec *p, const shape *sh, const view_pose *pose, int min_cut, int max_bad) {
    static scene with, plain;
    static uint8_t img[96000], ref[96000], whole[96000];
    float v[CAM_FIELDS];
    world_shaped(&with, p, sh); world_shaped(&plain, p, NULL);
    cam_make(v, pose, 8);
    CHECK_EQ(render(&with, v, img, 0), 96000);
    render(&plain, v, whole, 0);
    reference(&with, v, ref);
    int bad = 0, cut = 0;
    for (int i = 0; i < 96000; i++) { bad += img[i] != ref[i]; cut += whole[i] != ref[i]; }
    printf("test_grid_open: %s: %d px differ from the per-pixel reference (%.3f %%); the shape changes %d px against the whole face\n", name, bad, 100.0 * bad / 96000.0, cut);
    CHECK(cut >= min_cut);
    CHECK(bad <= max_bad);
}

static void check_oval_rays(void) {
    static scene s;
    static const pair_spec p = {5, 10, GRID_S, 13, 18, GRID_E, 0};
    static const shape sh = {1, {{-0.5f, 0.5f, 0.3f, 2.05f}, {-0.5f, 0.5f, 0.3f, 2.05f}}};
    tc_grid g;
    float o[GRID_OUT_FIELDS];
    int wrong = 0, through = 0, n = 0;
    world_shaped(&s, &p, &sh);
    g = grid_of(&s);
    for (int ia = -9; ia <= 9; ia++) for (int ih = 0; ih <= 20; ih++) {
        float a = 0.05f * (float)ia, h = 0.1f * (float)ih + 0.05f;
        float ea = a / 0.5f, eh = (h - 1.175f) / 0.875f, e = ea * ea + eh * eh;
        if (fabsf(e - 1.0f) < 0.08f) continue;
        int hit = tc_grid_ray(&g, 5.5f + a, 8.0f, h, 0.0f, 1.0f, 0.0f, 30.0f, o);
        int went = hit && (int)o[7] == 1, want = e < 1.0f;
        n++; through += want; wrong += went != want;
    }
    printf("test_grid_open: oval rays: %d of %d points through (formula), %d wrong\n", through, n, wrong);
    CHECK(wrong == 0 && through > 100);
}

static void check_centers(void) {
    static scene s;
    static const pair_spec ww = {5, 10, GRID_S, 13, 18, GRID_E, 0}, wf = {5, 10, GRID_S, 17, 17, GRID_FLOOR, 0};
    static const shape a = {0, {{-0.5f, 0.5f, 0.5f, 1.5f}, {-0.5f, 0.5f, 1.2f, 2.2f}}}, b = {1, {{-0.5f, 0.5f, 0.3f, 2.05f}, {-0.5f, 0.5f, -0.5f, 1.25f}}};
    tc_grid g;
    float chain[1] = {0.0f}, back[5], o[5];
    world_shaped(&s, &ww, &a);
    g = grid_of(&s);
    CHECK_EQ(tc_grid_transform(&g, chain, 1, 0, 0, 5.5f, 10.0f, 1.0f, o), 0);
    printf("test_grid_open: wall-wall height ranges 1.0 / 1.7: center A (5.5, 10, 1.0) -> (%.3f, %.3f, %.3f); end B center (14, 18.5, 1.7)\n", o[0], o[1], o[2]);
    CHECK(fabsf(o[0] - 14.0f) < 1e-4f && fabsf(o[1] - 18.5f) < 1e-4f && fabsf(o[2] - 1.7f) < 1e-4f);
    CHECK_EQ(tc_grid_transform(&g, chain, 1, 1, 0, o[0], o[1], o[2], back), 0);
    CHECK(fabsf(back[0] - 5.5f) < 1e-4f && fabsf(back[1] - 10.0f) < 1e-4f && fabsf(back[2] - 1.0f) < 1e-4f);
    world_shaped(&s, &wf, &b);
    g = grid_of(&s);
    CHECK_EQ(tc_grid_transform(&g, chain, 1, 0, 0, 5.5f, 10.0f, 1.175f, o), 0);
    printf("test_grid_open: wall -> bumped floor: center A (5.5, 10, 1.175) -> (%.3f, %.3f, %.3f); end B center (17.875, 17.5, floor)\n", o[0], o[1], o[2]);
    CHECK(fabsf(o[0] - 17.875f) < 1e-4f && fabsf(o[1] - 17.5f) < 1e-4f && fabsf(o[2] - s.cells[(17 * N + 17) * 2]) < 1e-4f);
}


void test_grid_open(void) {
    static const pair_spec ww = {5, 10, GRID_S, 13, 18, GRID_E, 0}, wf = {5, 10, GRID_S, 17, 17, GRID_FLOOR, 0}, fw = {5, 5, GRID_FLOOR, 13, 18, GRID_E, 2}, fc = {5, 5, GRID_FLOOR, 17, 17, GRID_CEIL, 1};
    static const shape oval = {1, {{-0.5f, 0.5f, 0.3f, 2.05f}, {-0.5f, 0.5f, 0.3f, 2.05f}}}, range = {0, {{-0.5f, 0.5f, 0.5f, 1.5f}, {-0.5f, 0.5f, 1.2f, 2.2f}}};
    static const shape flingw = {1, {{-0.5f, 0.5f, 0.3f, 2.05f}, {-0.5f, 0.5f, -0.5f, 1.25f}}}, flingf = {1, {{-0.5f, 0.5f, -0.5f, 1.25f}, {-0.5f, 0.5f, 0.3f, 2.05f}}}, drop = {1, {{-0.5f, 0.5f, -0.5f, 1.25f}, {-0.5f, 0.5f, -0.875f, 0.875f}}};
    view_pose a = {5.5f, 7.0f, 1.2f, 0.0f, 0.0f}, b = {5.9f, 6.2f, 1.2f, 12.0f, 6.0f}, c = {5.5f, 3.2f, 1.6f, 0.0f, 35.0f}, d = {5.5f, 3.4f, 1.6f, 0.0f, 28.0f};
    check_case("wall-wall, oval 1 x 1.75", &ww, &oval, &a, 1500, 0);
    check_case("wall-wall, oval, yawed and tilted", &ww, &oval, &b, 1000, 0);
    check_case("wall-wall, height range and offset", &ww, &range, &a, 1500, 8);
    check_case("wall -> bumped oval floor", &wf, &flingw, &a, 1500, 0);
    check_case("floor -> wall, both ovals, from above", &fw, &flingf, &c, 800, 0);
    check_case("floor -> ceiling, ovals, looking down", &fc, &drop, &d, 400, 0);
    {
        static const pair_spec ff = {5, 5, GRID_FLOOR, 17, 17, GRID_FLOOR, 1};
        static const shape side = {1, {{-0.5f, 0.5f, -0.5f, 0.5f}, {-0.5f, 0.2f, -0.5f, 0.1f}}};
        view_pose e = {5.5f, 3.4f, 1.6f, 0.0f, 35.0f};
        static scene sc;
        float chain = 0.0f, o[5];
        check_case("floor -> floor (rot 1), one-sided oval on B", &ff, &side, &e, 800, 50);
        world_shaped(&sc, &ff, &side);
        tc_grid g = grid_of(&sc);
        CHECK_EQ(tc_grid_transform(&g, &chain, 1, 0, 0, 5.5f, 5.5f, 0.5f, o), 0);
        printf("test_grid_open: floor -> floor center A (5.5, 5.5) -> (%.3f, %.3f); by hand (17.65, 17.7)\n", o[0], o[1]);
        CHECK(fabsf(o[0] - 17.65f) < 1e-4f && fabsf(o[1] - 17.7f) < 1e-4f);
    }
    {
        static const pair_spec bump = {5, 5, GRID_FLOOR, 13, 18, GRID_E, 2};
        static const shape sh = {1, {{-0.5f, 0.5f, 0.0f, 1.25f}, {-0.5f, 0.5f, 0.3f, 2.05f}}};
        view_pose side = {2.6f, 5.9f, 1.4f, 90.0f, 25.0f};
        check_case("bumped floor oval seen from the side", &bump, &sh, &side, 100, 0);
    }
    check_oval_rays();
    {
        static scene o;
        world_shaped(&o, &(pair_spec){5, 10, GRID_S, 13, 18, GRID_E, 0}, NULL);
        tc_grid g = grid_of(&o);
        const char *why = "";
        g.portals.len = 8 * 4;
        CHECK(tc_grid_check(&g, &why) != 0);
        {   /* Nine 8-float records are 72 floats, a multiple of 18. Field 7 of these records (0 or the cell size) is not the record length. */
            static float eight[72];
            for (int i = 0; i < 9; i++) { eight[i * 8] = 5; eight[i * 8 + 1] = 10; eight[i * 8 + 2] = GRID_S; eight[i * 8 + 3] = 13; eight[i * 8 + 4] = 18; eight[i * 8 + 5] = GRID_E; }
            g.portals = (tc_bytes){(const uint8_t *)eight, sizeof eight};
            CHECK(tc_grid_check(&g, &why) != 0);
            printf("test_grid_open: nine 8-number pairs: %s\n", why);
            g.portals = grid_of(&o).portals;
        }
        {
            static scene four;
            memset(&four, 0, sizeof four);
            room(&four, 2, 2, 9, 9, 0.0f, 3.0f); room(&four, 14, 14, 21, 21, 0.0f, 3.0f);
            for (int i = 0; i < 4; i++) portal(&four, 4 + i, 10, GRID_S, 13, 18 - i, GRID_E, 0);
            tc_grid g4 = grid_of(&four);
            CHECK(tc_grid_check(&g4, &why) == 0);
            four.portals[2 * GRID_PORTAL_FIELDS + 7] = 0.0f;
            CHECK(tc_grid_check(&g4, &why) != 0);
        }
        g.portals.len = GRID_PORTAL_FIELDS * 4;
        CHECK(tc_grid_check(&g, &why) == 0);
    }
    check_centers();
}
