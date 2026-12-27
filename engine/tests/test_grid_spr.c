#include "grid_scene.h"
#include "sheet.h"

typedef struct { pair_spec p; view_pose pose; int wall_entry; float entry; const pair_spec *then; } sprite_world;
static int sprite_case(const char *name, const sprite_world *w, float bx, float bz, float bh, int use_key, int want_min) {
    static scene s;
    static uint8_t base[96000];
    float v[CAM_FIELDS], img[5], chain[2] = {0.0f, 2.0f}, rec[GRID_SPR_FIELDS], o[GRID_OUT_FIELDS];
    int nchain = w->then ? 2 : 1;
    tc_cam c;
    tc_vcam vc;
    world(&s, 1, &w->p);
    if (w->then) portal(&s, w->then->ax, w->then->az, w->then->fa, w->then->bx, w->then->bz, w->then->fb, w->then->rot);
    mats_flat(&s, 1, 1, 1);
    tc_sheet_create(1, 16, 16, 8, 8);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) tc_sheet_set(x, y, 7);
    tc_grid g = grid_of(&s);
    cam_make(v, &w->pose, 4); cam_of(v, &c); tc_vcam_make(&c, &vc);
    CHECK_EQ(tc_grid_transform(&g, chain, nchain, 1, 0, bx, bz, bh, img), 0);
    float t[GRID_SPR_FIELDS] = {0.0f, use_key ? img[3] : 0.0f, 1, 0, 0, 16, 16, img[0], img[1], img[2] - 0.2f, 0.4f, 0.4f, 1.0f, 0.0f};
    memcpy(rec, t, sizeof t);
    render(&s, v, base, 0);
    tc_gridspr(rec, 1, &c);
    float hor = c.v[CAM_CY] - c.v[CAM_FOCAL] * c.v[CAM_TILT_S] / c.v[CAM_TILT_C], ts = (img[0] - vc.px) * vc.fx + (img[1] - vc.pz) * vc.fz;
    int got = 0, expect = 0, differ = 0;
    for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) {
        float a = ((float)x + 0.5f - c.v[CAM_CX]) / c.v[CAM_FOCAL], mh = (hor - ((float)y + 0.5f)) / c.v[CAM_FOCAL], lx = a * ts, hp = vc.h + mh * ts;
        float side = (img[0] - vc.px) * vc.rx + (img[1] - vc.pz) * vc.rz;
        int in_rect = ts > 0.0f && lx >= side - 0.2f && lx < side + 0.2f && hp >= img[2] - 0.2f && hp < img[2] + 0.2f, ink = tc_pget(x, y) && !base[y * 400 + x], through = 0;
        if (in_rect && use_key && tc_grid_ray(&g, vc.px, vc.pz, vc.h, vc.fx + a * vc.rx, vc.fz + a * vc.rz, mh, 1.0e4f, o)) {
            float enter = w->wall_entry ? w->entry - vc.pz : mh < 0.0f ? (w->entry - vc.h) / mh : 3.0e38f;
            through = (int)o[7] >= nchain && o[1] > ts && ts > enter;
        }
        got += ink; expect += in_rect && through; differ += ink != (in_rect && through);
    }
    printf("test_grid_open: sprite %s: %d ink px, %d expected from the per-pixel rays, %d differ\n", name, got, expect, differ);
    CHECK(expect >= want_min && differ * 20 <= (expect > 20 ? expect : 20));
    return got;
}

static void check_sprite_rows(void) {
    static scene s;
    static uint8_t base[96000], full[96000], band[96000];
    float v[CAM_FIELDS], rec[GRID_SPR_FIELDS] = {0, 0, 1, 0, 0, 16, 16, 8.0f, 5.0f, 0.0f, 2.0f, 2.0f, 1.0f, 0.0f};
    view_pose pose = {8.0f, 3.0f, 1.5f, 0.0f, 0.0f};
    tc_cam c;
    uint32_t units[2];
    chamber(&s);
    cam_make(v, &pose, 1); cam_of(v, &c);
    tc_sheet_create(1, 16, 16, 8, 8);
    tc_sheet_palt(SHEET_CLEAR, 1);
    for (int k = 0; k < 2; k++) {
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) tc_sheet_set(x, y, k == 0 || (y >= 5 && y <= 10) ? 7 : 0);
        render(&s, v, base, 0);
        uint32_t u0 = tc_chip_acc.pixels;
        tc_gridspr(rec, 1, &c);
        units[k] = tc_chip_acc.pixels - u0;
        for (int i = 0; i < 96000; i++) (k ? band : full)[i] = (uint8_t)tc_pget(i % 400, i / 400);
    }
    float hor = c.v[CAM_CY] - c.v[CAM_FOCAL] * c.v[CAM_TILT_S] / c.v[CAM_TILT_C], ya = hor - c.v[CAM_FOCAL] * (2.0f - 1.5f) / 2.0f, yz = hor - c.v[CAM_FOCAL] * (0.0f - 1.5f) / 2.0f;
    int ink = 0, differ = 0;
    for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) {
        int row = (int)(((float)y + 0.5f - ya) / (yz - ya) * 16.0f), want = full[y * 400 + x] && !base[y * 400 + x] && row >= 5 && row <= 10;
        ink += want; differ += (band[y * 400 + x] && !base[y * 400 + x]) != want;
    }
    printf("test_grid_open: sprite with ink in 6 of 16 rows: %d ink px, %d differ from the opaque one cut to those rows; cost %u units against %u for the opaque picture\n", ink, differ, units[1], units[0]);
    CHECK(ink > 1000);
    CHECK_EQ(differ, 0);
    CHECK(units[1] * 100 <= units[0] * 60);
}

static void sprite_all_sides(const char *name, int floor_floor, const view_pose *pose, float sx, float sz, float sh) {
    static scene s;
    static uint8_t auto_img[96000], hand[96000];
    float v[CAM_FIELDS], rec[GRID_SPR_FIELDS] = {8.0f, 0.0f, 1, 0, 0, 16, 16, sx, sz, sh, 1.0f, 1.8f, 1.0f, 0.0f}, o[5], chain;
    tc_cam c;
    memset(&s, 0, sizeof s);
    room(&s, 2, 2, 9, 9, 0.0f, 3.0f); room(&s, 14, 14, 21, 21, 0.0f, 3.0f);
    if (floor_floor) portal(&s, 5, 5, GRID_FLOOR, 17, 17, GRID_FLOOR, 1);
    else for (int i = 0; i < 3; i++) portal(&s, 4 + i, 10, GRID_S, 13, 18 - i, GRID_E, 0);
    mats_flat(&s, 1, 1, 1);
    tc_sheet_create(1, 16, 16, 8, 8);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) tc_sheet_set(x, y, 7);
    tc_grid g = grid_of(&s);
    cam_make(v, pose, 2);
    cam_of(v, &c);
    render(&s, v, hand, 0);
    for (int side = 0; side < 2 * tc_grid_portals(&g); side++) {
        float r2[GRID_SPR_FIELDS];
        memcpy(r2, rec, sizeof r2);
        chain = (float)side;
        tc_grid_transform(&g, &chain, 1, 1, 0, rec[7], rec[8], rec[9], o);
        r2[0] = 0.0f; r2[1] = o[3]; r2[7] = o[0]; r2[8] = o[1]; r2[9] = o[2]; r2[11] = rec[11] * o[4];
        tc_gridspr(r2, 1, &c);
    }
    for (int i = 0; i < 96000; i++) hand[i] = (uint8_t)tc_pget(i % 400, i / 400);
    render(&s, v, auto_img, 0);
    tc_gridspr(rec, 1, &c);
    int a = 0, h = 0, diff = 0;
    for (int i = 0; i < 96000; i++) { int d = tc_pget(i % 400, i / 400); a += d; h += hand[i]; diff += d != hand[i]; }
    printf("test_grid_open: sprite with bit 8, %s: %d ink px, by hand through every side %d, differ %d\n", name, a, h, diff);
    CHECK(a > 300);
    CHECK_EQ(diff, 0);
}
static void test_sprite_all_sides(void) {
    static const view_pose wall = {5.5f, 8.0f, 1.5f, 0.0f, 0.0f}, down = {5.5f, 3.4f, 1.6f, 0.0f, 35.0f};
    sprite_all_sides("wall pairs", 0, &wall, 17.5f, 17.5f, 0.0f);
    sprite_all_sides("floor -> floor", 1, &down, 17.5f, 17.5f, 0.3f);
}

void test_grid_spr(void) {
    check_sprite_rows();
    test_sprite_all_sides();
    static const sprite_world into_floor = {{5, 10, GRID_S, 17, 17, GRID_FLOOR, 0}, {5.5f, 7.0f, 1.2f, 0.0f, 0.0f}, 1, 10.0f, NULL}, down = {{5, 5, GRID_FLOOR, 13, 18, GRID_E, 2}, {5.5f, 3.2f, 1.6f, 0.0f, 35.0f}, 0, 0.0f, NULL};
    static const pair_spec up = {17, 17, GRID_CEIL, 3, 3, GRID_FLOOR, 0};
    static const sprite_world twice = {{5, 10, GRID_S, 17, 17, GRID_FLOOR, 0}, {5.5f, 7.0f, 1.2f, 0.0f, 0.0f}, 1, 10.0f, &up};
    sprite_case("wall -> floor, in the opening", &into_floor, 17.5f, 17.5f, 0.35f, 1, 150);
    sprite_case("wall -> floor, behind B's ceiling", &into_floor, 17.5f, 17.5f, 4.5f, 1, 0);
    sprite_case("wall -> floor, in front of the wall", &into_floor, 17.5f, 17.5f, -1.0f, 1, 0);
    sprite_case("wall -> floor, in the camera's own frame", &into_floor, 17.5f, 17.5f, 0.35f, 0, 0);
    sprite_case("floor -> wall, a cube below the floor opening", &down, 14.6f, 18.5f, 0.6f, 1, 100);
    sprite_case("wall -> floor, then ceiling -> floor: a sprite in the last frame", &twice, 3.5f, 3.5f, 1.5f, 1, 30);
}
