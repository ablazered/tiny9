#include <math.h>
#include <stdlib.h>
#include "run_host.h"
#include "algo.h"
#include "algo_cost.h"
#include "stack_mark.h"

static const char *program;
static void run_program(void) { run(program); step(0, 3); }

static void test_lua_checks(void) {
    uint32_t len;
    program = (const char *)slurp("tests/algo_checks_box.lua", &len);
    capture(run_program);
    if (tc_run_error() || strstr(console, "FAIL")) printf("%s%s\n", tc_run_error() ? tc_run_error() : "", console);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ((int)slot(1), 1);
    printf("test_algo_box: %d checks of algo_checks_box.lua passed\n", (int)slot(0));
    CHECK((int)slot(0) > 250);
}

static void test_redefinition(void) {
    static const char src[] =
        "function boxes_move(a, b) return a + b end\n"
        "function gridmove() return 'mine' end\n"
        "function box_query(x) return x * 2 end\n"
        "function _update() dset(0, boxes_move(1, 2)) dset(1, gridmove() == 'mine' and 1 or 0) dset(2, box_query(21)) dset(3, vec_collide ~= nil and 1 or 0) end\n"
        "function _draw() cls() end\n";
    run(src);
    CHECK(tc_run_error() == NULL);
    step(0, 5);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ((int)slot(0), 3); CHECK_EQ((int)slot(1), 1); CHECK_EQ((int)slot(2), 42); CHECK_EQ((int)slot(3), 1);
}

static uint32_t work_before;
static void begin(void) { work_before = tc_algo_work; }
static uint64_t work(void) { return tc_algo_work - work_before; }

enum { MAXB = 256 };
static float bx[MAXB * 4], hits[8 * TC_HIT_W];

static tc_view fview(float *p, uint32_t n) { return (tc_view){(uint8_t *)p, n, TC_AK_F32}; }

static void test_cost_units(void) {
    for (int n = 51; n <= 201; n += 150) {
        for (int k = 0; k < n; k++) { bx[4 * k] = (float)(k * 20); bx[4 * k + 1] = 0; bx[4 * k + 2] = 8; bx[4 * k + 3] = 8; }
        tc_view v = fview(bx, (uint32_t)n * 4);
        tc_box_list b = {&v, (uint32_t)n, 4, -1};
        tc_box_hits h = {NULL, 0, 0, 0};
        float pos[2];
        bx[0] = -50; bx[1] = 100;
        begin(); tc_boxes_move(&b, 0, -40, 100, &h, pos);
        CHECK_EQ(work(), TC_ALGO_BOX_CALL + (uint64_t)(n - 1) * TC_ALGO_BOX_TEST);
        bx[1] = 0; bx[0] = -30;
        h = (tc_box_hits){hits, 8, 0, 0};
        begin(); tc_boxes_move(&b, 0, 12 - 30 + 100, 0, &h, pos);
        CHECK_EQ(h.n, 1);
        CHECK_EQ(work(), TC_ALGO_BOX_CALL + (uint64_t)(n - 1) * TC_ALGO_BOX_TEST + TC_ALGO_BOX_HIT);
        begin(); tc_box_query(&b, 0, 0, 25, 8, &h);
        CHECK_EQ(work(), TC_ALGO_BOX_CALL + (uint64_t)n * TC_ALGO_BOX_SCAN + (uint64_t)h.n * TC_ALGO_BOX_HIT);
        printf("box cost: boxes_move %d boxes %u units (no hit), box_query %lu units\n", n, (unsigned)(TC_ALGO_BOX_CALL + (n - 1) * TC_ALGO_BOX_TEST), (unsigned long)work());
    }
    uint8_t g[40 * 20] = {0};
    tc_view gv = {g, sizeof g, TC_AK_U8};
    tc_cellgrid c = {&gv, 40, 20, 8, -1, 0, 0};
    int64_t cx, cy;
    float o[4];
    const float five[6] = {8, 8, 8, 8, 40, 0}, ten[6] = {8, 8, 8, 8, 80, 0};
    begin(); tc_gridmove(&c, five, o);
    CHECK_EQ(work(), TC_ALGO_CELL_CALL + 5 * TC_ALGO_CELL_PROBE);
    begin(); tc_gridmove(&c, ten, o);
    CHECK_EQ(work(), TC_ALGO_CELL_CALL + 10 * TC_ALGO_CELL_PROBE);
    begin(); tc_gridbox(&c, 0, 0, 16, 16, &cx, &cy);
    CHECK_EQ(work(), TC_ALGO_CELL_CALL + 4 * TC_ALGO_CELL_PROBE);
    float px[200], py[200], vx[200], vy[200];
    tc_view p[4] = {fview(px, 200), fview(py, 200), fview(vx, 200), fview(vy, 200)};
    for (int i = 0; i < 200; i++) { px[i] = py[i] = 5; vx[i] = vy[i] = 0; }
    tc_cellgrid c2 = {&gv, 40, 20, 8, -1, 0, 0};
    for (uint32_t n = 50; n <= 200; n += 150) {
        begin(); tc_vec_collide(&p[0], &p[1], &p[2], &p[3], n, &c2, 0, 1);
        CHECK_EQ(work(), TC_ALGO_VCOL_CALL + (uint64_t)n * (TC_ALGO_VCOL_BODY + 2 * TC_ALGO_VCOL_PROBE));
    }
    _Alignas(8) char scratch[32 * 24];
    float sg[8] = {0, 0, 30, 0, 0, 4, 30, 4};
    for (int n = 8; n <= 32; n += 24) {
        for (int k = 0; k < n; k++) { bx[4 * k] = (float)(k * 5); bx[4 * k + 1] = 0; bx[4 * k + 2] = 4; bx[4 * k + 3] = 8; }
        tc_view sv = fview(sg, 8), bv = fview(bx, (uint32_t)n * 4);
        tc_box_list bl = {&bv, (uint32_t)n, 4, -1};
        tc_box_hits h = {NULL, 0, 0, 0};
        begin(); tc_segs_boxes(&sv, 2, 4, &bl, 0, &h, scratch, NULL);
        uint64_t lg = (uint64_t)(32 - __builtin_clz((uint32_t)n - 1));
        CHECK(work() >= TC_ALGO_SEGS_CALL + (uint64_t)n * lg * TC_ALGO_SEGS_CIRCLE_LOG2 + 2 * TC_ALGO_SEGS_SEG);
    }
}

static uint32_t frame_cost_us(const char *setup, const char *call, int calls) {
    char src[900];
    snprintf(src, sizeof src, "%s\nfunction _update() for i = 1, %d do %s end end function _draw() end\n", setup, calls, call);
    run(src);
    CHECK(tc_run_error() == NULL);
    step(0, 3);
    return tc_chip_frame_cost().total_us;
}

static void cost_row(const char *name, const char *setup[2], const char *call[2]) {
    uint32_t t[2];
    for (int s = 0; s < 2; s++) t[s] = frame_cost_us(setup[s], call[s], 20) - frame_cost_us(setup[s], "", 20);
    printf("box cost: %-46s 20 calls, small %6u us   large %6u us\n", name, t[0], t[1]);
    CHECK(t[1] > t[0]);
}

static void test_cost_model(void) {
    const char *bsetup[2], *bcall[2];
    char s50[300], s200[300];
    snprintf(s50, sizeof s50, "local b = array(50 * 4, 'f32') for i = 0, 49 do b[4 * i] = i * 20 b[4 * i + 2] = 8 b[4 * i + 3] = 8 end b[1] = 100 local out = array(64, 'f32')");
    snprintf(s200, sizeof s200, "local b = array(200 * 4, 'f32') for i = 0, 199 do b[4 * i] = i * 20 b[4 * i + 2] = 8 b[4 * i + 3] = 8 end b[1] = 100 local out = array(64, 'f32')");
    bsetup[0] = s50; bsetup[1] = s200;
    bcall[0] = "boxes_move(b, 50, 0, -40, 100, out)"; bcall[1] = "boxes_move(b, 200, 0, -40, 100, out)";
    cost_row("boxes_move(b, 50 | 200, 0, -40, 100, out)", bsetup, bcall);
    bcall[0] = "box_query(b, 50, 0, 0, 25, 8, out)"; bcall[1] = "box_query(b, 200, 0, 0, 25, 8, out)";
    cost_row("box_query(b, 50 | 200, 0, 0, 25, 8, out)", bsetup, bcall);
    const char *gsetup[2] = {"local g = array(40 * 20, 'u8')", "local g = array(40 * 20, 'u8')"}, *gcall[2] = {"gridmove(g, 40, 8, 8, 8, 8, 16, 0)", "gridmove(g, 40, 8, 8, 8, 8, 160, 0)"};
    cost_row("gridmove(g, 40, 8, 8, 8, 8, 16 | 160, 0)", gsetup, gcall);
    const char *vsetup[2] = {"local g = array(40 * 20, 'u8') local px, py, vx, vy = array(50, 'f32'), array(50, 'f32'), array(50, 'f32'), array(50, 'f32')",
                             "local g = array(40 * 20, 'u8') local px, py, vx, vy = array(200, 'f32'), array(200, 'f32'), array(200, 'f32'), array(200, 'f32')"};
    const char *vcall[2] = {"vec_collide(px, py, vx, vy, 50, g, 40, 8, 0.5, 0.9)", "vec_collide(px, py, vx, vy, 200, g, 40, 8, 0.5, 0.9)"};
    cost_row("vec_collide(px, py, vx, vy, 50 | 200, ...)", vsetup, vcall);
}

static void test_box_max(void) {
    run("function _init()\n"
        "  local n = 8192\n"
        "  local b = array(4 * n + 4, 'f32')\n"
        "  for k = 0, n - 1 do b[4 * k] = 0 b[4 * k + 1] = 1000 b[4 * k + 2] = 8 b[4 * k + 3] = 8 end\n"
        "  b[0], b[1] = 0, 0 b[4 * (n - 1)], b[4 * (n - 1) + 1] = 50, 0\n"
        "  local x, y, h = boxes_move(b, n, 0, 100, 0)\n"
        "  dset(0, x) dset(1, h) dset(2, pcall(boxes_move, b, n + 1, 0, 100, 0) and 1 or 0)\n"
        "end\nfunction _update() end\nfunction _draw() end");
    step(0, 2);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ((int)slot(0), 42); CHECK_EQ((int)slot(1), 1); CHECK_EQ((int)slot(2), 0);
    static float big[TC_BOX_MAX * 4];
    for (int k = 0; k < TC_BOX_MAX; k++) { big[4 * k] = 0; big[4 * k + 1] = 1000; big[4 * k + 2] = 8; big[4 * k + 3] = 8; }
    big[0] = 0; big[1] = 0; big[4 * (TC_BOX_MAX - 1)] = 50; big[4 * (TC_BOX_MAX - 1) + 1] = 0;
    tc_view v = fview(big, TC_BOX_MAX * 4);
    tc_box_list b = {&v, TC_BOX_MAX, 4, -1};
    tc_box_hits h = {hits, 8, 0, 0};
    float pos[2];
    stack_paint();
    tc_boxes_move(&b, 0, 100, 0, &h, pos);
    const size_t used = stack_used();
    printf("test_algo_box: boxes_move of %d boxes takes %zu bytes of stack\n", TC_BOX_MAX, used);
    CHECK(used < 3 * 1024);                                             /* The 1 KB bit set is on the stack, and the task stack is 16 KB. */
}

void test_algo_box(void) {
    test_lua_checks();
    test_redefinition();
    test_box_max();
    test_cost_units();
    test_cost_model();
}
