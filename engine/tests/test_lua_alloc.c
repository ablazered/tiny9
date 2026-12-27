#include "run_host.h"

#define CALLS "10000"

#define HELPERS(X) \
    X("segs_circles", "segs_circles(sg, 8, cc, 8, out)") \
    X("segs_circles mode 1", "segs_circles(sg, 8, cc, 8, out, 1)") \
    X("segs_boxes", "segs_boxes(sg, 8, bx, 8, hout)") \
    X("boxes_move", "boxes_move(bx, 8, 0, 1, 1, hout)") \
    X("box_query", "box_query(bx, 8, 0, 0, 10, 10, hout)") \
    X("gridmove", "gridmove(g, 8, 4, 4, 3, 3, 1, 1)") \
    X("gridbox", "gridbox(g, 8, 4, 4, 3, 3)") \
    X("vec_collide", "vec_collide(px, py, vx, vy, 8, g, 8, 8)") \
    X("vec_step", "vec_step(px, py, vx, vy, 8, 0.1, 5)") \
    X("a:add", "px:add(py, 0.5)") X("a:mul", "px:mul(0.999)") X("a:clamp", "px:clamp(-9, 9)") X("a:wrap", "px:wrap(-9, 9)") X("a:lerp", "px:lerp(py, 0.1)") \
    X("flood", "g:flood(8, 0, 0, 0)") \
    X("rot", "rot(1, 2, 0.25)") X("polar", "polar(0.25, 3)") X("dist", "dist(0, 0, 3, 4)") X("dist2", "dist2(0, 0, 3, 4)") X("hypot", "hypot(3, 4)") X("unit", "unit(3, 4)") \
    X("approach", "approach(0, 10, 1)") X("round", "round(2.6, 0.5)") X("intercept", "intercept(0, 0, 1, 1, 2)") X("rect_hit", "rect_hit(0, 0, 4, 4, 2, 2, 4, 4)") \
    X("circ_hit", "circ_hit(0, 0, 3, 2, 0, 3)") X("circ_rect", "circ_rect(0, 0, 3, 1, 1, 4, 4)") X("seg_hit", "seg_hit(0, 0, 4, 4, 0, 4, 4, 0)") X("in_poly", "in_poly(pts, 1, 1)") \
    X("xform", "xform(rec, 4, 0.1, 1, 0, 0)") X("xform3", "xform3(rec3, 4, mat)") X("project", "project(rec3, 4, 100, 50, 50)") \
    X("a:sort", "idx:sort()") X("a:gather", "sel:gather(idx, idx)") X("a:scatter", "sel:scatter(idx, idx)") X("a:select", "idx:select(sel, 0, 5)") X("cull", "cull(rec, 4, 2, 0, nil, 0, 99)") \
    X("a:neighbors", "sel:neighbors(g, 8)") X("a:op", "px:op('sqrt')") X("sample", "sample(g, 8, 1.5, 2.5)") \
    X("drawlist", "drawlist('pset', rec, 4, 2)") X("shapelist", "shapelist(shp, 1)")

static const char *const names[] = {
#define NAME(n, c) n,
    HELPERS(NAME)
#undef NAME
};

static const char init[] =
    "local function fill(a, n, f) for i = 0, n - 1 do a[i] = f(i) end return a end "
    "function _init() "
    "sg = fill(array(32, 'f32'), 32, function(i) return i % 4 < 2 and (i // 4) * 5 + i % 4 or (i // 4) * 5 + 6 end) "
    "cc = fill(array(24, 'f32'), 24, function(i) return i % 3 == 2 and 4 or (i // 3) * 5 + 2 end) "
    "bx = fill(array(32, 'f32'), 32, function(i) return i % 4 < 2 and (i // 4) * 5 or 4 end) "
    "px, py, vx, vy = fill(array(8, 'f32'), 8, function(i) return i end), fill(array(8, 'f32'), 8, function(i) return 8 - i end), array(8, 'f32'), array(8, 'f32') "
    "out, hout, rec, rec3, mat = array(192, 'f32'), array(128, 'f32'), fill(array(8, 'f32'), 8, function(i) return i end), fill(array(12, 'f32'), 12, function(i) return i + 1 end), fill(array(9, 'f32'), 9, function(i) return i % 4 == 0 and 1 or 0 end) "
    "pts, shp = fill(array(8, 'f32'), 8, function(i) return ({0, 0, 4, 0, 4, 4, 0, 4})[i + 1] end), fill(array(2, 'f32'), 2, function() return 0 end) "
    "g, idx, sel = array(64, 'u8'), fill(array(8, 'i32'), 8, function(i) return 7 - i end), array(8, 'i32') "
    "end function _draw() end ";

/* Update 0 runs every helper once because the first call may grow the shared scratch buffer. */
static void build(char *prog, size_t cap) {
    size_t n = (size_t)snprintf(prog, cap, "%sfunction _update() K = (K or 0) + 1 local k = K - 1 if k == 0 then ", init);
#define WARM(nm, c) n += (size_t)snprintf(prog + n, cap - n, "%s ", c);
    HELPERS(WARM)
#undef WARM
    n += (size_t)snprintf(prog + n, cap - n, "return end ");
    int k = 1;
#define RUN(nm, c) n += (size_t)snprintf(prog + n, cap - n, "if k == %d then for i = 1, " CALLS " do %s end end ", k++, c);
    HELPERS(RUN)
#undef RUN
    snprintf(prog + n, cap - n, "end");
}

void test_lua_alloc(void) {
    static char prog[8192];
    build(prog, sizeof prog);
    run(prog);
    CHECK(tc_run_error() == NULL);
    const int count = (int)(sizeof names / sizeof *names);
    step(0, 1);
    for (int k = 1; k <= count; k++) {
        const uint32_t before = tc_lua_alloc_total();
        step(0, (uint32_t)k + 1);
        const uint32_t took = tc_lua_alloc_total() - before;
        if (took > 4096 || tc_run_error()) printf("  %s: %u bytes taken by %s calls %s\n", names[k - 1], took, CALLS, tc_run_error() ? tc_run_error() : "");
        CHECK(tc_run_error() == NULL);
        CHECK(took <= 4096);
    }
}
