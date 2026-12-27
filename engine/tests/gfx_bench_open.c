/* Benchmark of gridview portal openings and sprites seen through them on the chip cost model. Usage: sh tests/gfx_bench.sh */
#include <stdio.h>
#include "grid_scene.h"
#include "gfx_cost.h"
#include "sheet.h"

int test_failures;
uint64_t tc_host_entropy(void) { return 0x5EED; }
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

typedef struct { const char *name; pair_spec p; view_pose pose; int oval; float a[4], b[4]; } scene_spec;
static double ms_of(uint32_t units) { return (double)units * (double)tc_chip_coeff_ns(TC_CHIP_PIXEL) / 1.0e6; }

static void run(const scene_spec *sp, int cw, int sprite) {
    static scene s;
    float v[CAM_FIELDS], rec[GRID_SPR_FIELDS] = {0, 0, 1, 0, 0, 16, 16, 0, 0, 0, 0.4f, 0.4f, 1.0f, 0.0f}, img[5], chain = 0.0f;
    tc_cam c;
    double ms[2], base[2];
    world(&s, 1, &sp->p);
    portal_oval(&s, sp->oval);
    portal_box(&s, 0, sp->a[0], sp->a[1], sp->a[2], sp->a[3]); portal_box(&s, 1, sp->b[0], sp->b[1], sp->b[2], sp->b[3]);
    cam_make(v, &sp->pose, 4);
    v[CAM_CW] = (float)cw;
    cam_of(v, &c);
    tc_grid g = grid_of(&s);
    tc_grid_transform(&g, &chain, 1, 1, 0, sp->p.bx + 0.5f, sp->p.bz + 0.5f, 0.4f, img);
    rec[1] = img[3]; rec[7] = img[0]; rec[8] = img[1]; rec[9] = img[2] - 0.2f;
    for (int parts = 1; parts <= 2; parts++) {
        tc_par_set_max(parts);
        tc_grid nog = g;
        nog.portals.len = 0;
        screen_fill(0);
        uint32_t b0 = tc_chip_acc.pixels;
        tc_gridview(&nog, &c, &(const char *){""});
        base[parts - 1] = ms_of(tc_chip_acc.pixels - b0);
        screen_fill(0);
        uint32_t u0 = tc_chip_acc.pixels;
        tc_gridview(&g, &c, &(const char *){""});
        if (sprite) tc_gridspr(rec, 1, &c);
        ms[parts - 1] = ms_of(tc_chip_acc.pixels - u0);
    }
    printf("%-44s cw %d%s: %6.2f ms on 1 core, %6.2f ms on 2 cores (the same room as plain wall: %6.2f / %6.2f)\n", sp->name, cw, sprite ? ", cube" : "      ", ms[0], ms[1], base[0], base[1]);
}

int main(void) {
    tc_set_scale(1);
    tc_sheet_create(1, 16, 16, 8, 8);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) tc_sheet_set(x, y, 7);
    printf("chip profile %s, %u ns a pixel unit\n", tc_chip_profile(), (unsigned)tc_chip_coeff_ns(TC_CHIP_PIXEL));
    static const scene_spec specs[] = {
        {"wall-wall, whole faces", {5, 10, GRID_S, 13, 18, GRID_E, 0}, {5.5f, 7.0f, 1.2f, 0.0f, 0.0f}, 0, {0, 0, 0, 0}, {0, 0, 0, 0}},
        {"wall-wall, oval 1 x 1.75", {5, 10, GRID_S, 13, 18, GRID_E, 0}, {5.5f, 7.0f, 1.2f, 0.0f, 0.0f}, 1, {-0.5f, 0.5f, 0.3f, 2.05f}, {-0.5f, 0.5f, 0.3f, 2.05f}},
        {"wall -> floor, whole faces (window 1 cell)", {5, 10, GRID_S, 17, 17, GRID_FLOOR, 0}, {5.5f, 7.0f, 1.2f, 0.0f, 0.0f}, 0, {0, 0, 0, 0}, {0, 0, 0, 0}},
        {"wall -> floor, boxes 1 x 1.75, not ovals", {5, 10, GRID_S, 17, 17, GRID_FLOOR, 0}, {5.5f, 7.0f, 1.2f, 0.0f, 0.0f}, 0, {-0.5f, 0.5f, 0.3f, 2.05f}, {-0.5f, 0.5f, -0.5f, 1.25f}},
        {"wall-wall, box 1 x 1.75, not an oval", {5, 10, GRID_S, 13, 18, GRID_E, 0}, {5.5f, 7.0f, 1.2f, 0.0f, 0.0f}, 0, {-0.5f, 0.5f, 0.3f, 2.05f}, {-0.5f, 0.5f, 0.3f, 2.05f}},
        {"wall -> floor, ovals (wall 1 x 1.75, floor 1 x 1.75 bumped)", {5, 10, GRID_S, 17, 17, GRID_FLOOR, 0}, {5.5f, 7.0f, 1.2f, 0.0f, 0.0f}, 1, {-0.5f, 0.5f, 0.3f, 2.05f}, {-0.5f, 0.5f, -0.5f, 1.25f}},
        {"floor -> wall, ovals, from above", {5, 5, GRID_FLOOR, 13, 18, GRID_E, 2}, {5.5f, 3.2f, 1.6f, 0.0f, 35.0f}, 1, {-0.5f, 0.5f, -0.5f, 1.25f}, {-0.5f, 0.5f, 0.3f, 2.05f}},
        {"wall -> floor, ovals, 1.5 m from the wall", {5, 10, GRID_S, 17, 17, GRID_FLOOR, 0}, {5.5f, 8.5f, 1.2f, 0.0f, 0.0f}, 1, {-0.5f, 0.5f, 0.3f, 2.05f}, {-0.5f, 0.5f, -0.5f, 1.25f}},
    };
    for (int i = 0; i < (int)(sizeof specs / sizeof specs[0]); i++) for (int cw = 1; cw <= 4; cw *= 2) { run(&specs[i], cw, 0); if (cw == 2) run(&specs[i], cw, 1); }
    return 0;
}
