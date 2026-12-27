/* Array methods. i: first index (default 0). n: count (default: all that fit). step >= 1. Second array: bi (default i), bstep (default step). Spans are clipped. */
#include "lua_algo.h"
#include "lua_array.h"
#include "algo_cost.h"

tc_span tc_algo_span_at(lua_State *L, const tc_view *v, int ii, int ni, int si, uint32_t i_default, uint32_t step_default) {
    int32_t i = lua_isnoneornil(L, ii) ? (int32_t)i_default : p8_i32(L, ii);
    int32_t step = lua_isnoneornil(L, si) ? (int32_t)step_default : p8_i32(L, si);
    if (step < 1) luaL_argerror(L, si, "the step must be 1 or more");
    uint32_t start = i < 0 ? v->n : (uint32_t)i;
    uint32_t fit = start >= v->n ? 0 : (v->n - start + (uint32_t)step - 1) / (uint32_t)step;
    int32_t want = ni <= 0 || lua_isnoneornil(L, ni) ? INT32_MAX : p8_i32(L, ni);
    return (tc_span){*v, start, want < 0 ? 0 : (uint32_t)want < fit ? (uint32_t)want : fit, (uint32_t)step};
}

static tc_view self_view(lua_State *L) {
    tc_view v;
    if (!tc_array_view(L, 1, &v)) luaL_typeerror(L, 1, "tc.array");
    return v;
}

tc_view tc_algo_array_arg(lua_State *L, int i) {
    tc_view v;
    if (!tc_array_view(L, i, &v)) luaL_argerror(L, i, "an array expected");
    return v;
}

static void spans(lua_State *L, int b_arg, int ii, int ni, int si, int bi, int bs, tc_span *a, tc_span *b) {
    tc_view av = self_view(L), bv = tc_algo_array_arg(L, b_arg);
    *a = tc_algo_span_at(L, &av, ii, ni, si, 0, 1);
    *b = tc_algo_span_at(L, &bv, bi, 0, bs, a->i, a->step);
}

static int a_add(lua_State *L) {
    tc_span a, b;
    spans(L, 2, 4, 5, 6, 7, 8, &a, &b);
    tc_bulk_add(a, b, lua_isnoneornil(L, 3) ? 1.0f : p8_num(L, 3));
    lua_settop(L, 1);
    return 1;
}

static int a_mul(lua_State *L) {
    tc_view av = self_view(L);
    tc_span a = tc_algo_span_at(L, &av, 3, 4, 5, 0, 1);
    if (lua_isuserdata(L, 2)) {
        tc_view bv = tc_algo_array_arg(L, 2);
        tc_span b = tc_algo_span_at(L, &bv, 6, 0, 7, a.i, a.step);
        tc_bulk_mul(a, &b, 0);
    } else tc_bulk_mul(a, NULL, p8_num(L, 2));
    lua_settop(L, 1);
    return 1;
}

static int a_clamp(lua_State *L) {
    tc_view av = self_view(L);
    tc_bulk_clamp(tc_algo_span_at(L, &av, 4, 5, 6, 0, 1), p8_num(L, 2), p8_num(L, 3));
    lua_settop(L, 1);
    return 1;
}

static int a_wrap(lua_State *L) {   /* Wraps into [lo, hi). */
    tc_view av = self_view(L);
    tc_bulk_wrap(tc_algo_span_at(L, &av, 4, 5, 6, 0, 1), p8_num(L, 2), p8_num(L, 3));
    lua_settop(L, 1);
    return 1;
}

static int a_lerp(lua_State *L) {
    tc_span a, b;
    spans(L, 2, 4, 5, 6, 7, 8, &a, &b);
    tc_bulk_lerp(a, b, p8_num(L, 3));
    lua_settop(L, 1);
    return 1;
}

static int l_vec_step(lua_State *L) {
    tc_view v[4];
    uint32_t n = UINT32_MAX;
    for (int k = 0; k < 4; k++) { v[k] = tc_algo_array_arg(L, 1 + k); if (v[k].n < n) n = v[k].n; }
    if (!lua_isnoneornil(L, 5)) { int32_t c = p8_i32(L, 5); n = c < 0 ? 0 : (uint32_t)c < n ? (uint32_t)c : n; }
    tc_vec_step(&v[0], &v[1], &v[2], &v[3], n, lua_isnoneornil(L, 6) ? 0.0f : p8_num(L, 6), lua_isnoneornil(L, 7) ? 0.0f : p8_num(L, 7));
    return 0;
}

static int overlaps_bytes(const tc_view *a, const tc_view *b) {
    const uint8_t *ae = a->p + (size_t)a->n * tcv_size(a->kind), *be = b->p + (size_t)b->n * tcv_size(b->kind);
    return a->p < be && b->p < ae;
}

enum { MAX_SEGS_CIRCLES = 1 << 16 };

/* segs_circles returns the hit count (with out) or a list of {seg, circle, t} (without out). Indices start at 0. */
static int l_segs_circles(lua_State *L) {
    tc_view segs = tc_algo_array_arg(L, 1), circles = tc_algo_array_arg(L, 3), out;
    int32_t ns = p8_i32(L, 2), nc = p8_i32(L, 4), mode = lua_isnoneornil(L, 6) ? 0 : p8_i32(L, 6);
    int32_t ss = lua_isnoneornil(L, 7) ? 4 : p8_i32(L, 7), cs = lua_isnoneornil(L, 8) ? 3 : p8_i32(L, 8);
    if (ss < 4) luaL_argerror(L, 7, "a segment record is at least 4 numbers");
    if (cs < 3) luaL_argerror(L, 8, "a circle record is at least 3 numbers");
    if (ns < 0 || nc < 0 || ns > MAX_SEGS_CIRCLES || nc > MAX_SEGS_CIRCLES) return luaL_error(L, "segs_circles: ns and nc are 0 to %d", MAX_SEGS_CIRCLES);
    if ((uint64_t)ns * (uint32_t)ss > segs.n + (uint32_t)(ss - 4) && ns) return luaL_argerror(L, 2, "more segments than the array holds");
    if ((uint64_t)nc * (uint32_t)cs > circles.n + (uint32_t)(cs - 3) && nc) return luaL_argerror(L, 4, "more circles than the array holds");
    int has_out = !lua_isnoneornil(L, 5);
    uint32_t cap = 4096;
    tc_seg_hit *hits;
    if (has_out) {
        out = tc_algo_array_arg(L, 5);
        if (out.kind != TC_AK_F32) return luaL_argerror(L, 5, "out must be an f32 array (3 numbers a hit: seg, circle, t)");
        cap = out.n / 3;
    }
    /* Hits are written to out as int records and then converted to floats. The shared scratch is used when out is absent or overlaps an input. */
    const int in_out = has_out && !overlaps_bytes(&out, &segs) && !overlaps_bytes(&out, &circles);
    const size_t sc = tc_segs_circles_scratch((uint32_t)nc);
    uint8_t *mem = tc_algo_scratch(L, sc + (in_out ? 0 : (size_t)cap * sizeof *hits));
    hits = in_out ? (tc_seg_hit *)out.p : (tc_seg_hit *)(mem + sc);
    int full;
    static const char order_key;
    uint32_t *order = tc_algo_order(L, &order_key, (uint32_t)nc);
    uint32_t n = tc_segs_circles(&segs, (uint32_t)ns, (uint32_t)ss, &circles, (uint32_t)nc, (uint32_t)cs, mode, hits, cap, mem, &full, order);
    if (full) p8_note("segs_circles-cap", has_out ? "segs_circles: out is full, the rest of the hits are dropped" : "segs_circles: more than 4096 hits; the rest are dropped");
    if (has_out) {
        for (uint32_t k = 0; k < n; k++) {
            float f[3] = {(float)hits[k].seg, (float)hits[k].circle, hits[k].t};
            memcpy(out.p + 12 * (size_t)k, f, 12);
        }
        lua_pushinteger(L, n);
        return 1;
    }
    lua_createtable(L, (int)n, 0);
    for (uint32_t k = 0; k < n; k++) {
        lua_createtable(L, 3, 0);
        lua_pushinteger(L, hits[k].seg); lua_rawseti(L, -2, 1);
        lua_pushinteger(L, hits[k].circle); lua_rawseti(L, -2, 2);
        lua_pushnumber(L, hits[k].t); lua_rawseti(L, -2, 3);
        lua_rawseti(L, -2, (lua_Integer)k + 1);
    }
    tc_algo_units((uint64_t)n * 2 * TC_ALGO_HEAP_ALLOC);
    return 1;
}

void tc_algo_bulk_open(lua_State *L) {
    static const luaL_Reg methods[] = {{"add", a_add}, {"mul", a_mul}, {"clamp", a_clamp}, {"wrap", a_wrap}, {"lerp", a_lerp}, {NULL, NULL}};
    static const luaL_Reg globals[] = {{"vec_step", l_vec_step}, {"segs_circles", l_segs_circles}, {NULL, NULL}};
    tc_algo_add_methods(L, methods);
    lua_pushglobaltable(L);
    luaL_setfuncs(L, globals, 0);
    lua_pop(L, 1);
}
