/* Box array: x, y, w, h every `stride` numbers (4, or 6+ with type at 4 and layer at 5), from index 0. Hit buffer: f32, TC_HIT_W per hit. */
#include "lua_algo.h"
#include "algo_cost.h"
#include <stdio.h>

enum { MAX_SEGS_BOXES = 1 << 16, DEFAULT_CELL = 8 };

static int32_t opt_i32(lua_State *L, int i, int32_t dflt) { return lua_isnoneornil(L, i) ? dflt : p8_i32(L, i); }

static tc_box_list boxes_arg(lua_State *L, tc_view *v, int arr, int n_arg, int stride_arg, int mask_arg, uint32_t *fit) {
    *v = tc_algo_array_arg(L, arr);
    int32_t stride = opt_i32(L, stride_arg, 4), n = p8_i32(L, n_arg);
    if (stride < 4 || stride == 5) luaL_argerror(L, stride_arg, "a box record is 4 numbers, or 6 and more (type at 4, layer at 5)");
    uint32_t need = stride >= 6 ? 6 : 4;
    *fit = v->n < need ? 0 : (v->n - need) / (uint32_t)stride + 1;
    return (tc_box_list){v, n < 0 ? 0 : (uint32_t)n < *fit ? (uint32_t)n : *fit, (uint32_t)stride, opt_i32(L, mask_arg, -1)};
}

static tc_box_hits hits_arg(lua_State *L, int i, tc_view *out) {
    if (lua_isnoneornil(L, i)) return (tc_box_hits){NULL, 0, 0, 0};
    *out = tc_algo_array_arg(L, i);
    if (out->kind != TC_AK_F32) luaL_argerror(L, i, "out must be an f32 array (TC_HIT_W = 8 numbers a hit)");
    return (tc_box_hits){(float *)out->p, out->n / TC_HIT_W, 0, 0};
}

static void note_full(const tc_box_hits *h, const char *name) {
    if (!h->full) return;
    char key[32], msg[96];
    snprintf(key, sizeof key, "%s-cap", name);
    snprintf(msg, sizeof msg, "%s: out is full, the rest of the hits are dropped", name);
    p8_note(key, msg);
}

static int l_boxes_move(lua_State *L) {
    tc_view v, o;
    uint32_t fit;
    tc_box_list b = boxes_arg(L, &v, 1, 2, 8, 7, &fit);
    int32_t i = p8_i32(L, 3);
    float gx = p8_num(L, 4), gy = p8_num(L, 5), pos[2];
    tc_box_hits h = hits_arg(L, 6, &o);
    if (i < 0 || (uint32_t)i >= fit) return luaL_argerror(L, 3, "i is not a box of the array");
    if (b.n > TC_BOX_MAX) return luaL_error(L, "boxes_move: at most %d boxes", TC_BOX_MAX);
    tc_boxes_move(&b, (uint32_t)i, gx, gy, &h, pos);
    note_full(&h, "boxes_move");
    p8_push(L, pos[0]); p8_push(L, pos[1]); lua_pushinteger(L, h.n);
    return 3;
}

static int l_box_query(lua_State *L) {
    tc_view v, o;
    uint32_t fit;
    tc_box_list b = boxes_arg(L, &v, 1, 2, 9, 8, &fit);
    float x = p8_num(L, 3), y = p8_num(L, 4), w = p8_num(L, 5), h = p8_num(L, 6);
    tc_box_hits hits = hits_arg(L, 7, &o);
    tc_box_query(&b, x, y, w, h, &hits);
    note_full(&hits, "box_query");
    lua_pushinteger(L, hits.n);
    return 1;
}

static int l_segs_boxes(lua_State *L) {
    tc_view segs = tc_algo_array_arg(L, 1), boxes, o;
    int32_t ns = p8_i32(L, 2), nb = p8_i32(L, 4), mode = opt_i32(L, 6, 0), ss = opt_i32(L, 7, 4);
    if (ss < 4) luaL_argerror(L, 7, "a segment record is at least 4 numbers");
    if (ns < 0 || nb < 0 || ns > MAX_SEGS_BOXES || nb > MAX_SEGS_BOXES) return luaL_error(L, "segs_boxes: ns and nb are 0 to %d", MAX_SEGS_BOXES);
    if (ns && (uint64_t)ns * (uint32_t)ss > segs.n + (uint32_t)(ss - 4)) return luaL_argerror(L, 2, "more segments than the array holds");
    uint32_t fit;
    tc_box_list b = boxes_arg(L, &boxes, 3, 4, 8, 9, &fit);
    if (nb > (int32_t)fit) return luaL_argerror(L, 4, "more boxes than the array holds");
    tc_box_hits h = hits_arg(L, 5, &o);
    void *scratch = tc_algo_scratch(L, tc_segs_boxes_scratch(b.n) + 1);
    static const char order_key;
    tc_segs_boxes(&segs, (uint32_t)ns, (uint32_t)ss, &b, mode, &h, scratch, tc_algo_order(L, &order_key, b.n));
    note_full(&h, "segs_boxes");
    lua_pushinteger(L, h.n);
    return 1;
}

static tc_cellgrid cells_arg(lua_State *L, tc_view *v, int g, int w_arg, int cell_arg, int mask_arg, int oneway_arg, int outside_arg) {
    *v = tc_algo_array_arg(L, g);
    int32_t w = p8_i32(L, w_arg), cell = opt_i32(L, cell_arg, DEFAULT_CELL);
    if (w < 1) luaL_argerror(L, w_arg, "the grid width must be 1 or more");
    if (cell < 1) luaL_argerror(L, cell_arg, "the cell size must be 1 or more");
    return (tc_cellgrid){v, w, (int32_t)(v->n / (uint32_t)w), cell, opt_i32(L, mask_arg, -1), oneway_arg ? opt_i32(L, oneway_arg, 0) : 0, outside_arg ? tc_algo_flag(L, outside_arg) : 0};
}

/* gridmove(grid, w, x, y, bw, bh, dx, dy, [cell=8], [mask=-1], [oneway], [outside]) -> x, y, hx, hy */
static int l_gridmove(lua_State *L) {
    tc_view v;
    tc_cellgrid c = cells_arg(L, &v, 1, 2, 9, 10, 11, 12);
    float in[6], out[4];
    for (int k = 0; k < 6; k++) in[k] = p8_num(L, 3 + k);
    tc_gridmove(&c, in, out);
    for (int k = 0; k < 4; k++) p8_push(L, out[k]);
    return 4;
}

static int l_gridbox(lua_State *L) {
    tc_view v;
    tc_cellgrid c = cells_arg(L, &v, 1, 2, 7, 8, 0, 9);
    int64_t cx, cy, n = tc_gridbox(&c, p8_int(L, 3), p8_int(L, 4), p8_int(L, 5), p8_int(L, 6), &cx, &cy);
    lua_pushinteger(L, (lua_Integer)(n > INT32_MAX ? INT32_MAX : n)); lua_pushinteger(L, (lua_Integer)cx); lua_pushinteger(L, (lua_Integer)cy);
    return 3;
}

/* vec_collide(px, py, vx, vy, n, grid, gw, cell, [bounce=0], [friction=1], [mask=-1]) -> blocked bodies. Default n: shortest array. */
static int l_vec_collide(lua_State *L) {
    tc_view a[4], g;
    uint32_t n = UINT32_MAX;
    for (int k = 0; k < 4; k++) { a[k] = tc_algo_array_arg(L, 1 + k); if (a[k].n < n) n = a[k].n; }
    if (!lua_isnoneornil(L, 5)) { int32_t c = p8_i32(L, 5); n = c < 0 ? 0 : (uint32_t)c < n ? (uint32_t)c : n; }
    tc_cellgrid c = cells_arg(L, &g, 6, 7, 8, 11, 0, 0);
    uint32_t blocked = tc_vec_collide(&a[0], &a[1], &a[2], &a[3], n, &c, lua_isnoneornil(L, 9) ? 0.0f : p8_num(L, 9), lua_isnoneornil(L, 10) ? 1.0f : p8_num(L, 10));
    lua_pushinteger(L, blocked);
    return 1;
}

void tc_algo_box_open(lua_State *L) {
    static const luaL_Reg globals[] = {{"boxes_move", l_boxes_move}, {"box_query", l_box_query}, {"segs_boxes", l_segs_boxes}, {"gridmove", l_gridmove}, {"gridbox", l_gridbox},
                                       {"vec_collide", l_vec_collide}, {NULL, NULL}};
    lua_pushglobaltable(L);
    luaL_setfuncs(L, globals, 0);
    lua_pop(L, 1);
}
