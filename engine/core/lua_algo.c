#include "lua_algo.h"
#include <math.h>
#include "lauxlib.h"
#include "lua_array.h"
#include "lua_blob.h"
#include "sheet.h"
#include "algo_cost.h"

/* One scratch buffer per state. Bindings do not call into Lua, so sharing is safe. Requests over TC_ALGO_SCRATCH_KEEP get their own userdata. */
enum { TC_ALGO_SCRATCH_KEEP = 64 * 1024 };
static const char scratch_key;

void *tc_algo_scratch(lua_State *L, size_t bytes) {
    if (bytes > TC_ALGO_SCRATCH_KEEP) return lua_newuserdatauv(L, bytes, 0);
    lua_rawgetp(L, LUA_REGISTRYINDEX, &scratch_key);
    void *p = lua_touserdata(L, -1);
    if (!p || lua_rawlen(L, -1) < bytes) {
        size_t cap = bytes + bytes / 4 + 1024;
        p = lua_newuserdatauv(L, cap > TC_ALGO_SCRATCH_KEEP ? TC_ALGO_SCRATCH_KEEP : cap, 0);
        lua_pushvalue(L, -1);
        lua_rawsetp(L, LUA_REGISTRYINDEX, &scratch_key);
        lua_remove(L, -2);
    }
    return p;
}

/* Per state and key: a count, then n indices in the x order of the last call. Zeroed when new. NULL above TC_ALGO_ORDER_MAX. Pushes one value. */
enum { TC_ALGO_ORDER_MAX = 16384 };

uint32_t *tc_algo_order(lua_State *L, const void *key, uint32_t n) {
    if (n > TC_ALGO_ORDER_MAX) return NULL;
    lua_rawgetp(L, LUA_REGISTRYINDEX, key);
    uint32_t *p = lua_touserdata(L, -1);
    if (!p || lua_rawlen(L, -1) < ((size_t)n + 1) * sizeof *p) {
        const size_t cap = (size_t)n + n / 4 + 64;
        p = lua_newuserdatauv(L, (cap + 1) * sizeof *p, 0);
        p[0] = 0;
        lua_pushvalue(L, -1);
        lua_rawsetp(L, LUA_REGISTRYINDEX, key);
        lua_remove(L, -2);
    }
    return p;
}

static int64_t q16(lua_State *L, int i) {
    float f = lua_isnoneornil(L, i) ? 0.0f : p8_num(L, i);
    f = f < 0 ? -f : f;
    return (int64_t)((double)(f < 8388607.0f ? f : 8388607.0f) * 65536.0);
}

static int l_noise(lua_State *L) {
    tc_algo_units(TC_ALGO_NOISE);
    uint32_t n;
    if (tc_noise_q16(q16(L, 1), q16(L, 2), q16(L, 3), &n)) return luaL_error(L, "noise: not enough memory for its table (the program holds the rest of its memory)");
    p8_push(L, (float)n / 65536.0f);
    return 1;
}

static int l_noise_seed(lua_State *L) { tc_noise_seed((uint32_t)p8_i32(L, 1)); return 0; }

static int l_noise_detail(lua_State *L) {
    tc_noise_detail(p8_i32(L, 1), lua_isnoneornil(L, 2) ? 0 : (int64_t)floor((double)p8_num(L, 2) * 65536.0 + 0.5));
    return 0;
}

static void rule_at(lua_State *L, int i, uint16_t *birth, uint16_t *survive) {
    *birth = 1 << 3; *survive = 1 << 2 | 1 << 3;
    if (!lua_isnoneornil(L, i) && tc_life_rule(luaL_checkstring(L, i), birth, survive)) luaL_argerror(L, i, "a rule like \"B3/S23\" expected");
}

static int l_life(lua_State *L) {
    uint16_t birth, survive;
    tc_view s, d;
    int live;
    if (lua_type(L, 1) == LUA_TNUMBER) {
        int a = p8_int(L, 1), b = p8_int(L, 2);
        if (a < 0 || a >= TC_SHEETS || b < 0 || b >= TC_SHEETS || a == b) return luaL_error(L, "life: two different sheets 0..3 expected");
        rule_at(L, 3, &birth, &survive);
        live = tc_life_step_sheet(a, b, birth, survive, tc_algo_flag(L, 4));
        if (live < 0) return luaL_error(L, "life: the sheets must be the same size");
        lua_pushinteger(L, live);
        return 1;
    }
    if (!tc_array_view(L, 1, &s) || !tc_array_view(L, 2, &d)) return luaL_error(L, "life(src, dst, w, [rule], [wrap]): src and dst must be arrays (or two sheet numbers)");
    if (!lua_isnumber(L, 3)) return luaL_argerror(L, 3, "the width of the grid (a number) expected: life(src, dst, w, [rule], [wrap])");
    int w = p8_i32(L, 3);
    if (w < 1 || s.n < (uint32_t)w) return luaL_argerror(L, 3, "width must be between 1 and #src");
    int h = (int)(s.n / (uint32_t)w);
    if (s.p == d.p) return luaL_argerror(L, 2, "dst must be a different array than src");
    if (d.n < (uint32_t)w * (uint32_t)h) return luaL_argerror(L, 2, "dst is smaller than the grid");
    rule_at(L, 4, &birth, &survive);
    int fast = s.kind == TC_AK_U8 && d.kind == TC_AK_U8;
    live = tc_life_step(&s, &d, w, h, birth, survive, tc_algo_flag(L, 5));
    tc_algo_units((uint64_t)((uint32_t)(w * h)) * (fast ? TC_ALGO_LIFE_CELL : TC_ALGO_LIFE_GENERIC_CELL));
    lua_pushinteger(L, live);
    return 1;
}

static int l_shuffle(lua_State *L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_Integer n = luaL_len(L, 1);
    for (lua_Integer i = n; i > 1; i--) {
        lua_Integer j = 1 + (lua_Integer)tc_rnd((uint32_t)i);
        lua_geti(L, 1, i);
        lua_geti(L, 1, j);
        lua_seti(L, 1, i);
        lua_seti(L, 1, j);
    }
    tc_algo_units((uint64_t)n * TC_ALGO_SHUFFLE_ELEMENT);
    lua_settop(L, 1);
    return 1;
}

static size_t cut(const char *p, size_t n, int chars) {
    size_t i = 0;
    for (; i < n && chars > 0; chars--) for (i++; i < n && (p[i] & 0xC0) == 0x80; i++) {}
    return i;
}

static int chars_in(const char *p, size_t n) {
    int c = 0;
    for (size_t i = 0; i < n; i++) c += (p[i] & 0xC0) != 0x80;
    return c;
}

typedef struct { lua_State *L; luaL_Buffer b; int len, lines, open; } wrapper;

static void flush(wrapper *w) {
    if (!w->open) luaL_buffinit(w->L, &w->b);
    luaL_pushresult(&w->b);
    lua_rawseti(w->L, -2, ++w->lines);
    w->open = 0;
    w->len = 0;
}

static void add(wrapper *w, const char *p, size_t n) {
    if (!w->open) { luaL_buffinit(w->L, &w->b); w->open = 1; }
    luaL_addlstring(&w->b, p, n);
}

static int l_wrap(lua_State *L) {
    size_t n;
    const char *s = luaL_checklstring(L, 1, &n);
    int cols = p8_int(L, 2);
    cols = cols < 1 ? 1 : cols;
    wrapper w = {L, {0}, 0, 0, 0};
    lua_newtable(L);
    for (size_t i = 0; i <= n; ) {
        size_t j = i;
        while (j < n && s[j] != '\n') j++;
        const char *q = s + i, *e = s + j;
        while (q < e) {
            while (q < e && (*q == ' ' || *q == '\t' || *q == '\r')) q++;
            const char *word = q;
            while (q < e && *q != ' ' && *q != '\t' && *q != '\r') q++;
            size_t wn = (size_t)(q - word);
            int wc = chars_in(word, wn);
            while (wc > cols) {
                if (w.len) flush(&w);
                size_t k = cut(word, wn, cols);
                add(&w, word, k); w.len = cols; flush(&w);
                word += k; wn -= k; wc -= cols;
            }
            if (wn == 0) continue;
            if (w.len && w.len + 1 + wc > cols) flush(&w);
            if (w.len) { add(&w, " ", 1); w.len++; }
            add(&w, word, wn);
            w.len += wc;
        }
        flush(&w);
        i = j + 1;
    }
    tc_algo_units(TC_ALGO_WRAP_CALL + (uint64_t)n * TC_ALGO_WRAP_CHAR);
    return 1;
}

static tc_view view_of(lua_State *L) {
    tc_view v;
    if (!tc_array_view(L, 1, &v)) luaL_typeerror(L, 1, "tc.array");
    return v;
}

static void range(lua_State *L, int ai, int ni, uint32_t len, uint32_t *start, uint32_t *n) {
    int32_t i = lua_isnoneornil(L, ai) ? 0 : p8_i32(L, ai);
    *start = i < 0 || (uint32_t)i > len ? len : (uint32_t)i;
    int32_t c = lua_isnoneornil(L, ni) ? INT32_MAX : p8_i32(L, ni);
    *n = c < 0 ? 0 : (uint32_t)c > len - *start ? len - *start : (uint32_t)c;
}


static double value_at(const tc_view *v, uint32_t i) {
    if (v->kind != TC_AK_F32) return tcv_get(v, i);
    float f;
    memcpy(&f, v->p + 4 * (size_t)i, 4);
    return f;
}

static int a_sum(lua_State *L) {
    tc_view v = view_of(L);
    uint32_t start, n;
    range(L, 2, 3, v.n, &start, &n);
    double sum = 0;
    for (uint32_t i = start; i < start + n; i++) sum += value_at(&v, i);
    tc_algo_units((uint64_t)n * (v.kind == TC_AK_F32 ? TC_ALGO_SUM_F32_UNITS : TC_ALGO_SUM_UNITS));
    if (v.kind == TC_AK_F32) { lua_pushnumber(L, (lua_Number)sum); return 1; }
    lua_pushinteger(L, sum > 2147483647.0 ? INT32_MAX : sum < -2147483648.0 ? INT32_MIN : (lua_Integer)sum);
    return 1;
}

static tc_cell cell_arg(lua_State *L, int i) { tc_cell c = {p8_i32(L, i), p8_num(L, i)}; return c; }

static int match(lua_State *L, int count) {
    tc_view v = view_of(L);
    uint32_t start, n;
    range(L, 3, 4, v.n, &start, &n);
    tc_cell c = cell_arg(L, 2);
    uint8_t want[4];
    int es = tcv_size(v.kind), found = 0;
    tcv_encode(v.kind, &c, want);
    for (uint32_t i = start; i < start + n; i++) {
        if (memcmp(v.p + (size_t)i * es, want, (size_t)es)) continue;
        if (!count) { tc_algo_units((uint64_t)(i - start + 1) * TC_ALGO_MATCH_UNITS); lua_pushinteger(L, i); return 1; }
        found++;
    }
    tc_algo_units((uint64_t)n * TC_ALGO_MATCH_UNITS);
    if (count) lua_pushinteger(L, found); else lua_pushnil(L);
    return 1;
}

static int a_count(lua_State *L) { return match(L, 1); }
static int a_find(lua_State *L) { return match(L, 0); }

static int a_equal(lua_State *L) {
    tc_view a = view_of(L), b;
    uint32_t blen;
    const uint8_t *bytes;
    if (!tc_array_view(L, 2, &b)) {
        if (!(bytes = tc_blob_bytes(L, 2, &blen))) return luaL_argerror(L, 2, "an array or a data() blob expected");
        b = (tc_view){(uint8_t *)bytes, blen, TC_AK_U8};
    }
    uint32_t si, di, nb, na;
    range(L, 3, 99, b.n, &si, &nb);
    range(L, 4, 99, a.n, &di, &na);
    int whole = lua_isnoneornil(L, 5);
    uint32_t n = whole ? na : (uint32_t)(p8_i32(L, 5) < 0 ? 0 : p8_i32(L, 5));
    int same = whole ? na == nb : n <= na && n <= nb;
    if (same && a.kind == b.kind) same = !memcmp(a.p + (size_t)di * tcv_size(a.kind), b.p + (size_t)si * tcv_size(b.kind), (size_t)n * tcv_size(a.kind));
    else for (uint32_t i = 0; same && i < n; i++) same = value_at(&a, di + i) == value_at(&b, si + i);
    tc_algo_units(a.kind == b.kind ? (uint64_t)n * (uint32_t)tcv_size(a.kind) * TC_ALGO_EQUAL_BYTE_64THS / 64 : (uint64_t)n * TC_ALGO_SUM_UNITS);
    lua_pushboolean(L, same);
    return 1;
}

void tc_algo_add_methods(lua_State *L, const luaL_Reg *methods) {
    if (luaL_getmetatable(L, "tc.array") == LUA_TTABLE) {   /* The method table is the first upvalue of the metatable's __index (lua_array.c). */
        lua_getfield(L, -1, "__index");
        if (lua_iscfunction(L, -1) && lua_getupvalue(L, -1, 1)) {
            luaL_setfuncs(L, methods, 0);
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
}

void tc_algo_open(lua_State *L) {
    static const luaL_Reg globals[] = {{"noise", l_noise}, {"noise_seed", l_noise_seed}, {"noise_detail", l_noise_detail}, {"life", l_life},
                                       {"shuffle", l_shuffle}, {"wrap", l_wrap}, {NULL, NULL}};
    static const luaL_Reg methods[] = {{"sum", a_sum}, {"count", a_count}, {"find", a_find}, {"equal", a_equal}, {NULL, NULL}};
    tc_noise_reset();
    lua_pushglobaltable(L);
    luaL_setfuncs(L, globals, 0);
    lua_pop(L, 1);
    tc_algo_add_methods(L, methods);
    tc_algo_grid_open(L);
    tc_algo_bulk_open(L);
    tc_algo_ser_open(L);
    tc_algo_box_open(L);
    tc_algo_geom_open(L);
    tc_algo_xform_open(L);
    tc_algo_sort_open(L);
    tc_algo_math_open(L);
    tc_dlist_open(L);
}
