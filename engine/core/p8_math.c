/* PICO-8 semantics for numbers, random, input, time and saved slots. */
#include "p8.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "tc.h"
#include "tc_state.h"
#include "algo.h"
#include "algo_cost.h"

#define TAU 6.283185307179586

float p8_num(lua_State *L, int i) {
    float v = 0.0f;
    int ok = 0;
    switch (lua_type(L, i)) {
    case LUA_TNUMBER: case LUA_TSTRING: if (!lua_isinteger(L, i)) tc_algo_units(TC_LIB_FLOAT_ARG); v = (float)lua_tonumberx(L, i, &ok); if (!ok) v = 0.0f; break;
    case LUA_TBOOLEAN: v = lua_toboolean(L, i) ? 1.0f : 0.0f; break;
    default: break;
    }
    return v != v ? 0.0f : v;
}

int p8_int(lua_State *L, int i) {
    int ok;
    lua_Integer n = lua_tointegerx(L, i, &ok);          /* Integers within 2^24 are exact in float32. Larger ones would round, so they take the float path. */
    if (ok && n >= -16777216 && n <= 16777216) {
        if (!lua_isinteger(L, i)) tc_algo_units(TC_LIB_FLOAT_ARG);
        return (int)n;
    }
    float f = p8_num(L, i);
    if (f > 1e9f) return 1000000000;
    if (f < -1e9f) return -1000000000;
    int t = (int)f;
    return t - (f < (float)t);
}

int32_t p8_floor_i32(float f) {
    f = floorf(f);
    return f != f ? 0 : f >= 2147483648.0f ? INT32_MAX : f < -2147483648.0f ? INT32_MIN : (int32_t)f;
}

int32_t p8_i32(lua_State *L, int i) { return lua_isinteger(L, i) ? (int32_t)lua_tointeger(L, i) : p8_floor_i32(p8_num(L, i)); }

void p8_push(lua_State *L, float v) {
    if (v == floorf(v) && fabsf(v) < 2e9f) lua_pushinteger(L, (lua_Integer)v);
    else lua_pushnumber(L, v);
}

int p8_running;
static uint32_t seen[128];
static int nseen;

void p8_reset(void) { nseen = 0; }

void p8_log(const char *fmt, ...) {
    va_list ap;
    fputs("[tiny9] ", stdout);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    fputc('\n', stdout);
}

void p8_note(const char *key, const char *msg) {
    uint32_t h = 2166136261u;
    for (const char *c = key; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
    for (int i = 0; i < nseen; i++) if (seen[i] == h) return;
    if (nseen == (int)(sizeof seen / sizeof seen[0])) return;
    seen[nseen++] = h;
    p8_log("%s", msg);
}

int p8_prog_line(lua_State *L) {
    lua_Debug ar;
    for (int level = 1; lua_getstack(L, level, &ar) && lua_getinfo(L, "Sl", &ar); level++)
        if (!strcmp(ar.short_src, "prog") && ar.currentline > 0) return ar.currentline;
    return 0;
}

void p8_note_line(lua_State *L, const char *tag, const char *text) {
    char key[96], msg[160];
    tc_chip_acc.pixels += TC_LIB_SOFT_NOTE;
    int line = p8_prog_line(L);
    if (line) {
        snprintf(key, sizeof key, "%s@%d", tag, line);
        snprintf(msg, sizeof msg, "%s at line %d", text, line);
    } else {
        snprintf(key, sizeof key, "%s", tag);
        snprintf(msg, sizeof msg, "%s in a library function", text);
    }
    p8_note(key, msg);
}

static int m_note(lua_State *L) { p8_note(luaL_checkstring(L, 1), luaL_checkstring(L, 2)); return 0; }
static int m_printh(lua_State *L) {
    if (lua_gettop(L) >= 2 && !lua_isnil(L, 2)) p8_note("printh-file", "printh(s, file, ...): there are no files on Tiny9; the text goes to the debug console only");
    p8_log("%s", lua_isnoneornil(L, 1) ? "" : luaL_tolstring(L, 1, NULL));
    return 0;
}

static int m_flr(lua_State *L) { p8_push(L, floorf(p8_num(L, 1))); return 1; }
static int m_ceil(lua_State *L) { p8_push(L, ceilf(p8_num(L, 1))); return 1; }
static int m_abs(lua_State *L) { p8_push(L, fabsf(p8_num(L, 1))); return 1; }
/* A missing or nil argument counts as 0, as in PICO-8: min(x) is min(x, 0). */
static int m_min(lua_State *L) {
    float a = p8_num(L, 1), b = p8_num(L, 2);
    if (b <= a) a = b;
    for (int i = 3, n = lua_gettop(L); i <= n; i++) if ((b = p8_num(L, i)) < a) a = b;
    p8_push(L, a);
    return 1;
}
static int m_max(lua_State *L) {
    float a = p8_num(L, 1), b = p8_num(L, 2);
    if (b >= a) a = b;
    for (int i = 3, n = lua_gettop(L); i <= n; i++) if ((b = p8_num(L, i)) > a) a = b;
    p8_push(L, a);
    return 1;
}
static int m_sgn(lua_State *L) { lua_pushinteger(L, p8_num(L, 1) < 0 ? -1 : 1); return 1; }   /* sgn(0) is 1, as in PICO-8 */
static int m_sqrt(lua_State *L) { float x = p8_num(L, 1); p8_push(L, x > 0 ? sqrtf(x) : 0.0f); return 1; }

static int m_mid(lua_State *L) {
    float a = p8_num(L, 1), b = p8_num(L, 2), c = p8_num(L, 3);
    float lo = a < b ? a : b, hi = a < b ? b : a;
    p8_push(L, c < lo ? lo : c > hi ? hi : c);
    return 1;
}

static int m_sin(lua_State *L) { tc_algo_units(TC_LIB_SIN); p8_push(L, tc_turn_sin(p8_num(L, 1))); return 1; }   /* The angle is in turns. The sine is inverted: sin(0.25) = -1. */
static int m_cos(lua_State *L) { tc_algo_units(TC_LIB_SIN); p8_push(L, tc_turn_cos(p8_num(L, 1))); return 1; }

void tc_lua_charge_lib(int what);

static int m_atan2(lua_State *L) {   /* The angle of (dx, dy) in turns, with screen y pointing down: atan2(1, 0) = 0, atan2(0, -1) = 0.25. */
    tc_lua_charge_lib('t');
    p8_push(L, tc_turn_atan2(p8_num(L, 1), p8_num(L, 2)));
    return 1;
}

static int32_t clamp_i32(int64_t v) { return v > INT32_MAX ? INT32_MAX : v < INT32_MIN ? INT32_MIN : (int32_t)v; }

/* Integer helpers: argument fractions are floored, quotients are truncated toward zero (unlike //) and results are limited to int32. */
static int m_muldiv(lua_State *L) {
    int64_t a = p8_i32(L, 1), b = p8_i32(L, 2), c = p8_i32(L, 3);
    if (c == 0) { p8_note("muldiv", "muldiv(a, b, 0): division by zero gives 0"); lua_pushinteger(L, 0); return 1; }
    lua_pushinteger(L, clamp_i32(a * b / c));
    return 1;
}

static int m_idiv(lua_State *L) {
    int64_t a = p8_i32(L, 1), b = p8_i32(L, 2);
    if (b == 0) { p8_note("idiv", "idiv(a, 0): division by zero gives 0"); lua_pushinteger(L, 0); return 1; }
    lua_pushinteger(L, clamp_i32(a / b));
    return 1;
}

static int m_imod(lua_State *L) {
    int64_t a = p8_i32(L, 1), b = p8_i32(L, 2);
    if (b == 0) { p8_note("imod", "imod(a, 0): division by zero gives 0"); lua_pushinteger(L, 0); return 1; }
    lua_pushinteger(L, a % b);
    return 1;
}

static int m_u8(lua_State *L) { lua_pushinteger(L, (uint8_t)p8_i32(L, 1)); return 1; }
static int m_u16(lua_State *L) { lua_pushinteger(L, (uint16_t)p8_i32(L, 1)); return 1; }
static int m_i8(lua_State *L) { lua_pushinteger(L, (int8_t)p8_i32(L, 1)); return 1; }
static int m_i16(lua_State *L) { lua_pushinteger(L, (int16_t)p8_i32(L, 1)); return 1; }

/* The engine's PCG generator: a seed gives the same game on every target. */
static double unit(void) { return (double)(tc_rand() >> 8) / 16777216.0; }

/* rnd(t, weights) makes one generator draw. If every weight is 0, there is no draw and the result is nil. */
static int rnd_weighted(lua_State *L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    if (lua_type(L, 2) != LUA_TTABLE && lua_type(L, 2) != LUA_TUSERDATA) return luaL_argerror(L, 2, "rnd(t, weights) takes a table or an array of weights");
    const lua_Integer n = (lua_Integer)luaL_len(L, 1);
    if ((lua_Integer)luaL_len(L, 2) != n) return luaL_error(L, "rnd(t, weights): t has %d elements and weights has %d", (int)n, (int)luaL_len(L, 2));
    const lua_Integer base = lua_type(L, 2) == LUA_TUSERDATA ? 0 : 1;   /* array() indices start at 0, table indices at 1. */
    tc_algo_units(TC_ALGO_RND_PICK_CALL + (uint64_t)n * (base ? TC_ALGO_RND_PICK_ELEM : TC_ALGO_RND_PICK_ARRAY_ELEM));
    double sum = 0.0;
    for (lua_Integer i = 1; i <= n; i++) {
        int ok;
        lua_geti(L, 2, base - 1 + i);
        const double w = lua_tonumberx(L, -1, &ok);
        lua_pop(L, 1);
        if (!ok || w < 0.0 || w != w) return luaL_error(L, "rnd(t, weights): weights[%d] must be a number of 0 or more", (int)i);
        sum += w;
    }
    if (n < 1 || !(sum > 0.0)) { lua_pushnil(L); return 1; }
    const double r = unit() * sum;
    double acc = 0.0;
    lua_Integer pick = 0;
    for (lua_Integer i = 1; i <= n; i++) {
        lua_geti(L, 2, base - 1 + i);
        const double w = lua_tonumber(L, -1);
        lua_pop(L, 1);
        if (w <= 0.0) continue;
        pick = i;
        acc += w;
        if (r < acc) break;
    }
    lua_geti(L, 1, pick);
    return 1;
}

/* rnd_normal uses the Box-Muller method. */
static int m_rnd_normal(lua_State *L) {
    const float mean = lua_isnoneornil(L, 1) ? 0.0f : p8_num(L, 1), sd = lua_isnoneornil(L, 2) ? 1.0f : p8_num(L, 2);
    const double u1 = ((double)(tc_rand() >> 8) + 1.0) / 16777217.0, u2 = unit();
    tc_algo_units(TC_ALGO_RND_NORMAL);
    p8_push(L, (float)(sqrt(-2.0 * log(u1)) * cos(TAU * u2) * sd + mean));
    return 1;
}

static int m_rnd(lua_State *L) {
    if (lua_type(L, 1) == LUA_TTABLE) {
        if (!lua_isnoneornil(L, 2)) return rnd_weighted(L);
        lua_Integer n = (lua_Integer)luaL_len(L, 1);
        if (n < 1) return 0;
        lua_geti(L, 1, 1 + (lua_Integer)tc_rnd((uint32_t)n));
        return 1;
    }
    float n = lua_isnoneornil(L, 1) ? 1.0f : p8_num(L, 1);
    float v = (float)(unit() * n);
    if (n > 0 && v >= n) v = nextafterf(n, 0.0f);
    p8_push(L, v);
    return 1;
}

static int m_rnd_state(lua_State *L) {
    tc_pcg g;
    char b[16];
    tc_rand_state(&g);
    for (int i = 0; i < 8; i++) { b[i] = (char)(g.state >> (8 * i)); b[8 + i] = (char)(g.inc >> (8 * i)); }
    lua_pushlstring(L, b, sizeof b);
    return 1;
}

static int m_rnd_restore(lua_State *L) {
    size_t n;
    const unsigned char *b = (const unsigned char *)lua_tolstring(L, 1, &n);
    if (lua_type(L, 1) != LUA_TSTRING || n != 16) { p8_note("rnd_restore", "rnd_restore(s) takes the value rnd_state() returned"); return 0; }
    tc_pcg g = {0, 0};
    for (int i = 0; i < 8; i++) { g.state |= (uint64_t)b[i] << (8 * i); g.inc |= (uint64_t)b[8 + i] << (8 * i); }
    tc_rand_restore(&g);
    return 0;
}

/* All bits of x affect the seed. The base unit is 1/4096, as in the WASM import. */
static void seed_from(lua_State *L) {
    if (lua_isinteger(L, 1)) { tc_srand((uint64_t)((int64_t)lua_tointeger(L, 1) * 4096)); return; }
    const float v = p8_num(L, 1);
    if (!(v > -2147483648.0f && v < 2147483648.0f)) { uint32_t b; memcpy(&b, &v, 4); tc_srand((uint64_t)b << 32 | 0x80000000u); return; }
    const double x = (double)v * 4096.0, step = floor(x);
    tc_srand((uint64_t)(int64_t)step + ((uint64_t)((x - step) * 1048576.0) << 44));
}
static int m_srand(lua_State *L) { seed_from(L); return 0; }
int p8_std_randomseed(lua_State *L) { seed_from(L); return 0; }

int p8_std_random(lua_State *L) {
    if (lua_gettop(L) == 0) { lua_pushnumber(L, (float)unit()); return 1; }
    int lo = 1, hi = p8_int(L, 1);
    if (lua_gettop(L) >= 2) { lo = hi; hi = p8_int(L, 2); }
    else if (hi == 0) { lua_pushinteger(L, (lua_Integer)(int32_t)tc_rand()); return 1; }
    if (lo > hi) { int t = lo; lo = hi; hi = t; }
    lua_pushinteger(L, lo + (lua_Integer)tc_rnd((uint32_t)((int64_t)hi - lo + 1)));
    return 1;
}

const uint32_t p8_btn_bit[TC_BTN_COUNT] = { TC_BTN_LEFT, TC_BTN_RIGHT, TC_BTN_UP, TC_BTN_DOWN, TC_BTN_A, TC_BTN_B, TC_BTN_X, TC_BTN_Y, TC_BTN_START, TC_BTN_SELECT };

static int pressed(int i) {
    return tc_btnrep(p8_btn_bit[i], 15 * tc_fps() / 30, 4 * tc_fps() / 30);
}

static int buttons(lua_State *L, int (*test)(int)) {
    if (lua_isnoneornil(L, 1)) {
        int bits = 0;
        uint32_t used = tc_input_used();   /* Reading the whole bit field does not cause the host to show X and Y. */
        if (p8_int(L, 2) == 0) for (int i = 0; i < TC_BTN_COUNT; i++) bits |= test(i) << i;
        tc_input_set_used(used);
        lua_pushinteger(L, bits);
        return 1;
    }
    if (lua_type(L, 1) == LUA_TSTRING && !strcmp(lua_tostring(L, 1), "mouse")) {
        p8_note_line(L, "pointer", TC_POINTER_NOTE);
        lua_pushboolean(L, 0);
        return 1;
    }
    int i = p8_int(L, 1);
    lua_pushboolean(L, i >= 0 && i < TC_BTN_COUNT && p8_int(L, 2) == 0 && test(i));
    return 1;
}

static int held(int i) { return tc_btn(p8_btn_bit[i]); }
static int m_btn(lua_State *L) { return buttons(L, held); }
/* btnp: a rate below 1 counts as 1. No delay means PICO-8 repeat. A delay <= 0 reports only the press. */
static int m_btnp(lua_State *L) {
    if (lua_isnoneornil(L, 1) || lua_type(L, 1) == LUA_TSTRING || lua_isnoneornil(L, 2)) return buttons(L, pressed);
    int rate = lua_isnoneornil(L, 3) ? 4 * tc_fps() / 30 : p8_int(L, 3);
    lua_pushboolean(L, p8_c_btnp(p8_int(L, 1), p8_int(L, 2), rate));
    return 1;
}

static int m_time(lua_State *L) { p8_push(L, p8_running ? (float)tc_frame() / (float)tc_fps() : 0.0f); return 1; }

static int m_stat(lua_State *L) {
    switch (p8_int(L, 1)) {
    case 0: lua_pushinteger(L, lua_gc(L, LUA_GCCOUNT)); break;
    case 1: p8_push(L, (float)tc_chip_frame_cost().total_us * (float)tc_fps() / 1e6f); break;
    case 7: case 8: lua_pushinteger(L, tc_fps()); break;
    case 30: case 31: case 32: case 33: case 34: case 35: case 36: case 37: case 38: case 39:
        p8_note_line(L, "pointer", TC_POINTER_NOTE); lua_pushinteger(L, 0); break;
    default: lua_pushinteger(L, 0); break;
    }
    return 1;
}

int p8_tostr(lua_State *L) {
    tc_algo_units(TC_LIB_TOSTR);
    switch (lua_type(L, 1)) {
    case LUA_TNONE: case LUA_TNIL: lua_pushstring(L, lua_gettop(L) ? "[nil]" : ""); break;
    case LUA_TFUNCTION: lua_pushstring(L, "[function]"); break;
    case LUA_TTABLE: if (luaL_getmetafield(L, 1, "__tostring") == LUA_TNIL) { lua_pushstring(L, "[table]"); break; }
        lua_pop(L, 1);
        luaL_tolstring(L, 1, NULL);
        break;
    case LUA_TNUMBER: {
        int flags = p8_int(L, 2);
        if (flags & 3) {
            float v = p8_num(L, 1);
            int32_t raw = (int32_t)(uint32_t)(int64_t)((double)v * 65536.0);
            char text[24];
            if (flags & 1) {
                if (flags & 2) snprintf(text, sizeof text, "0x%08x", (unsigned)raw);
                else snprintf(text, sizeof text, "0x%04x.%04x", ((unsigned)raw >> 16) & 0xFFFF, (unsigned)raw & 0xFFFF);
            } else snprintf(text, sizeof text, "%d", (int)raw);
            lua_pushstring(L, text);
        }
        else luaL_tolstring(L, 1, NULL);
        break;
    }
    default: luaL_tolstring(L, 1, NULL); break;
    }
    return 1;
}

/* dget/dset(0..63): 64 slots of 4 bytes at the start of the program's 4 KB save, each the bit pattern of a float32. */
static int slot(lua_State *L) { int i = p8_int(L, 1); return i >= 0 && i < 64 ? i : -1; }

static int m_dget(lua_State *L) {
    float v = 0.0f;
    int i = slot(L);
    if (i >= 0) tc_save_get(4 * i, &v, 4);
    p8_push(L, v != v ? 0.0f : v);
    return 1;
}

static int m_dset(lua_State *L) {
    float v = p8_num(L, 2);
    int i = slot(L);
    if (i >= 0) tc_save_put(4 * i, &v, 4);
    return 0;
}

const luaL_Reg p8_math_funcs[] = {
    {"flr", m_flr}, {"ceil", m_ceil}, {"abs", m_abs}, {"min", m_min}, {"max", m_max}, {"mid", m_mid}, {"sgn", m_sgn},
    {"sqrt", m_sqrt}, {"sin", m_sin}, {"cos", m_cos}, {"atan2", m_atan2}, {"rnd", m_rnd}, {"rnd_normal", m_rnd_normal}, {"srand", m_srand}, {"rnd_state", m_rnd_state}, {"rnd_restore", m_rnd_restore}, {"muldiv", m_muldiv}, {"idiv", m_idiv}, {"imod", m_imod}, {"u8", m_u8}, {"u16", m_u16}, {"i8", m_i8}, {"i16", m_i16},
    {"btn", m_btn}, {"btnp", m_btnp}, {"time", m_time}, {"t", m_time}, {"stat", m_stat}, {"tostr", p8_tostr},
    {"dget", m_dget}, {"dset", m_dset}, {"printh", m_printh}, {"_note", m_note},
    {NULL, NULL}
};
