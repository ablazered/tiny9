#include "lua_p8.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lualib.h"
#include "lobject.h"
#include "cart.h"
#include "p8.h"
#include "p8_lua.inc"
#include "tc.h"
#include "algo_cost.h"

extern int tc_lua_p8;
extern int tc_lua_strip;
extern int (*tc_lua_nilcall)(lua_State *L);
const char *tc_lua_callname(lua_State *L, const char **name);
extern void (*tc_lua_parse_note)(const char *what, int line);

static TC_STATE int fps = 30;
static int soft_errors;
static char last_soft[200];
static uint32_t seen_errors[64];
static int nseen_errors;

#define NOMEM "there is no PICO-8 memory map on Tiny9 (no peek/poke of 0x0000..0xffff); keep data in Lua tables, or in array(n, \"u8\") (a[i] counts from 0)"

static const struct { const char *name, *hint; } HINTS[] = {
    {"peek", NOMEM}, {"peek2", NOMEM}, {"peek4", NOMEM}, {"poke", NOMEM}, {"poke2", NOMEM}, {"poke4", NOMEM},
    {"memcpy", "there is no PICO-8 memory map to copy in; copy a table, or use array(n, \"u8\") with a:copy(src, si, di, n)"},
    {"memset", "there is no PICO-8 memory map to fill; fill a table, or use array(n, \"u8\") with a:fill(v, i, n)"},
    {"reload", "the program is read-only, so there is nothing to reload or store back; keep tables in Lua, big data in data() blobs, saves in dset/dget"},
    {"cstore", "the program is read-only, so there is nothing to reload or store back; keep tables in Lua, big data in data() blobs, saves in dset/dget"},
    {"save", "there is one program per cart and it cannot be written; saves go through dset/dget"},
    {"folder", "there is no file system on Tiny9"}, {"ls", "there is no file system on Tiny9"}, {"resume", "stop() leaves the program for the shell; there is nothing to resume"},
    {"trace", "there is no stack trace console; log with printh(s)"},
    {"info", "there is no code size or token count on Tiny9"}, {"serial", "there are no GPIO pins or serial channels on Tiny9"},
    {"text", "use print(s, x, y, c)"}, {"drawText", "use print(s, x, y, c)"},
    {"playSound", "use sfx(\"coin\")"}, {"play_sound", "use sfx(\"coin\")"}, {"beep", "use sfx(\"blip\")"}, {"sound", "use sfx(\"coin\")"},
    {"clear", "use cls()"}, {"clrscr", "use cls()"}, {"circle", "use circ(x, y, r, c) or circfill"},
    {"rectangle", "use rect(x0, y0, x1, y1, c) or rectfill"}, {"drawLine", "use line(x0, y0, x1, y1, c)"},
    {"floor", "use flr(x)"}, {"round", "use flr(x + 0.5)"}, {"random", "use rnd(n)"}, {"rand", "use rnd(n)"}, {"randomseed", "use srand(n)"},
    {"pow", "use the ^ operator"}, {"sleep", "nothing blocks; count frames in _update()"}, {"wait", "nothing blocks; count frames in _update()"},
    {"delay", "nothing blocks; count frames in _update()"}, {"getch", "read buttons with btn(0..9) in _update()"},
    {"input", "read buttons with btn(0..9) in _update()"}, {"keypressed", "read buttons with btnp(0..9)"},
    {"keydown", "read buttons with btn(0..9)"}, {"mouse", TC_POINTER_NOTE}, {"getmouse", TC_POINTER_NOTE},
    {"loadstring", "code cannot be loaded at run time; the program is one file"}, {"load", "carts and code cannot be loaded at run time; one program per cart (exit() returns to the shell)"},
    {"dofile", "there are no files; the program is one file"}, {"loadfile", "there are no files; the program is one file"},
    {"collectgarbage", "memory is managed by the engine"},
};

static int nilcall(lua_State *L) {            /* calling nil never stops a frame: a global gets its hint, any other name (field, method, local) one note */
    const char *name = NULL, *kind = tc_lua_callname(L, &name);
    char msg[160], key[80];
    if (!kind) kind = "value";
    if (!name) name = "?";
    if (strcmp(kind, "global") != 0) {
        if (!strcmp(name, "?") && tc_lua_strip && (!strcmp(kind, "value") || !strcmp(kind, "local") || !strcmp(kind, "upvalue"))) {
            lua_Debug ar = {0};
            const int line = lua_getstack(L, 0, &ar) && lua_getinfo(L, "l", &ar) ? ar.currentline : 0;
            snprintf(msg, sizeof msg, "line %d: a local or upvalue is nil; the call is ignored (`-- debug: names` as the first line shows its name)", line);
            snprintf(key, sizeof key, "unnamed:%d", line);
        } else {
            snprintf(msg, sizeof msg, "%s '%s' is nil; the call is ignored", kind, name);
            snprintf(key, sizeof key, "%s:%s", kind, name);
        }
        p8_note(key, msg);
        return 1;
    }
    snprintf(msg, sizeof msg, "%s() is not defined; the call is ignored", name);
    for (size_t i = 0; i < sizeof HINTS / sizeof HINTS[0]; i++)
        if (!strcmp(HINTS[i].name, name)) { snprintf(msg, sizeof msg, "%s() is not available on Tiny9; %s", name, HINTS[i].hint); break; }
    p8_note(name, msg);
    return 1;
}

static void parse_note(const char *what, int line) {
    char key[64], msg[120];
    snprintf(key, sizeof key, "parse:%.30s:%d", what, line);
    snprintf(msg, sizeof msg, "%s at line %d", what, line);
    p8_note(key, msg);
}

void (*tc_p8_parse_notes(void (*hook)(const char *, int)))(const char *, int) {
    void (*old)(const char *, int) = tc_lua_parse_note;
    tc_lua_parse_note = hook;
    return old;
}

static void set_int(lua_State *L, const char *name, int v) { lua_pushinteger(L, v); lua_setfield(L, -2, name); }

static int all_loops[64];
static int nall_loops;

static const char *skip_blank(const char *p) { while (*p == ' ' || *p == '\t') p++; return p; }

static const char *skip_name(const char *p) {
    const char *q = p;
    while ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9') || *q == '_') q++;
    return q == p ? NULL : q;
}

static int is_all_loop(const char *line, size_t n) {
    char buf[256];
    size_t m = n < sizeof buf - 1 ? n : sizeof buf - 1;
    memcpy(buf, line, m);
    buf[m] = 0;
    const char *p = skip_blank(buf);
    if (strncmp(p, "for", 3) != 0 || (p[3] != ' ' && p[3] != '\t')) return 0;
    p = skip_name(skip_blank(p + 3));
    if (!p) return 0;
    p = skip_blank(p);
    if (*p++ != ',') return 0;
    p = skip_name(skip_blank(p));
    if (!p) return 0;
    p = skip_blank(p);
    if (strncmp(p, "in", 2) != 0) return 0;
    p = skip_blank(p + 2);
    if (strncmp(p, "all", 3) != 0) return 0;
    return *skip_blank(p + 3) == '(';
}

static void find_all_loops(const char *s, uint32_t len) {
    const char *end = s + len;
    int line = 1;
    nall_loops = 0;
    for (const char *p = s; p < end; line++) {
        const char *e = memchr(p, '\n', (size_t)(end - p));
        if (!e) e = end;
        if (nall_loops < (int)(sizeof all_loops / sizeof all_loops[0]) && is_all_loop(p, (size_t)(e - p))) all_loops[nall_loops++] = line;
        p = e < end ? e + 1 : end;
    }
}

static int all_note(lua_State *L) {
    tc_algo_units(TC_LIB_ALL_NOTE);
    int line = p8_prog_line(L);
    for (int i = 0; i < nall_loops; i++)
        if (all_loops[i] == line) { p8_note_line(L, "all-pair", "for i, v in all(t): i is the element"); break; }
    return 0;
}

/* The prelude is compiled, dumped without debug information and loaded again to use less heap. */
typedef struct { char *p; size_t n, cap; } dump_buf;

static int dump_writer(lua_State *L, const void *p, size_t sz, void *ud) {
    dump_buf *d = ud;
    (void)L;
    if (d->n + sz > d->cap) {
        size_t cap = (d->n + sz) * 2;
        char *q = realloc(d->p, cap);
        if (!q) return 1;
        d->p = q;
        d->cap = cap;
    }
    memcpy(d->p + d->n, p, sz);
    d->n += sz;
    return 0;
}

extern void (*tc_lua_closed)(lua_State *L, Proto *f);

typedef struct { const uint8_t *z; uint8_t buf[P8_Z_CHUNK]; } z_reader;

static const char *z_read(lua_State *L, void *ud, size_t *size) {
    z_reader *r = ud;
    uint32_t stored = r->z[0] | (uint32_t)r->z[1] << 8, raw = r->z[2] | (uint32_t)r->z[3] << 8;
    *size = 0;
    if (!stored) return NULL;
    tc_inflate_res res;
    if (tc_inflate_dict(r->z + 4, stored, r->buf, sizeof r->buf, tc_dict_v1, tc_dict_v1_len, &res) || res.out_len != raw || res.in_used != stored) luaL_error(L, "the prelude text is damaged");
    tc_algo_units((uint64_t)stored * TC_EXPAND_INFLATE_IN + (uint64_t)raw * TC_EXPAND_INFLATE_OUT);
    r->z += 4 + stored;
    *size = raw;
    return (const char *)r->buf;
}

static int load_stripped(lua_State *L, const uint8_t *z) {
    dump_buf d = {0};
    z_reader rd;
    rd.z = z;
    void (*const closed)(lua_State *, Proto *) = tc_lua_closed;
    tc_lua_closed = NULL;            /* The first compile is discarded, so its arrays stay in the heap. */
    int r = lua_load(L, z_read, &rd, "=p8", "t");
    tc_lua_closed = closed;
    if (r != LUA_OK) return r;
    if (lua_dump(L, dump_writer, &d, 1) != 0) { free(d.p); return LUA_ERRMEM; }
    lua_pop(L, 1);
    lua_gc(L, LUA_GCCOLLECT);
    r = luaL_loadbufferx(L, d.p, d.n, "=p8", "b");
    free(d.p);
    return r;
}

/* The engine's API functions (global name -> the function), outside the Lua heap: taken once everything is registered, extended when a part of the prelude
 * loads (_api_set), compared with the globals after the program's top level and _init: each one the program replaced gets one note. Names are kept as hashes. */
enum { API_MAX = 640 };
static struct { uint32_t h; const void *p; } api_tab[API_MAX];
static int n_api;

static uint32_t name_hash(const char *s) { uint32_t h = 2166136261u; for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u; return h; }
static int api_find(uint32_t h) { for (int i = 0; i < n_api; i++) if (api_tab[i].h == h) return i; return -1; }
static void api_put(const char *name, const void *p) {
    uint32_t h = name_hash(name);
    int i = api_find(h);
    if (i < 0 && n_api < API_MAX) { i = n_api++; api_tab[i].h = h; }
    if (i >= 0) api_tab[i].p = p;
}
static int l_api_same(lua_State *L) { int i = api_find(name_hash(luaL_checkstring(L, 1))); lua_pushboolean(L, i >= 0 && api_tab[i].p == lua_topointer(L, 2)); return 1; }
static int l_api_set(lua_State *L) { api_put(luaL_checkstring(L, 1), lua_topointer(L, 2)); return 0; }

void tc_p8_api(lua_State *L, int check) {
    if (!check) n_api = 0;
    lua_pushglobaltable(L);
    lua_pushnil(L);
    while (lua_next(L, -2)) {
        if (lua_type(L, -2) == LUA_TSTRING) {
            const char *k = lua_tostring(L, -2);
            if (!check) { if (lua_isfunction(L, -1) && k[0] != '_') api_put(k, lua_topointer(L, -1)); }
            else {
                int i = api_find(name_hash(k));
                if (i >= 0 && api_tab[i].p != lua_topointer(L, -1)) {
                    char key[80], msg[200];
                    snprintf(key, sizeof key, "assign:%.60s", k);
                    snprintf(msg, sizeof msg, "the program replaced %.60s(), which is a Tiny9 function; its own version runs from now on (rename it if that was not intended)", k);
                    p8_note(key, msg);
                    api_tab[i].p = lua_topointer(L, -1);
                }
            }
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
}

static unsigned parts_loaded;

/* _part(name) runs a part of the prelude on first use. A part is bytecode from tools/prelude_code.py, as compiling in mid-frame is too slow on the ESP32-S3. */
_Static_assert(sizeof(lua_Integer) == 4 && sizeof(lua_Number) == 4, "the bytecode of the prelude's parts is made with LUA_32BITS");
static int l_part(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    for (unsigned i = 0; i < sizeof p8_parts / sizeof p8_parts[0]; i++) {
        if (strcmp(p8_parts[i].name, name) != 0) continue;
        if (parts_loaded >> i & 1) return 0;
        parts_loaded |= 1u << i;
        tc_algo_units((uint64_t)p8_parts[i].len * TC_LIB_PART_BYTE);
        if (luaL_loadbufferx(L, (const char *)p8_parts[i].code, p8_parts[i].len, "=p8", "b") != LUA_OK) return lua_error(L);
        lua_call(L, 0, 0);
        return 0;
    }
    return luaL_error(L, "_part: no part '%s'", name);
}

const char *tc_p8_open(lua_State *L, const char *src, uint32_t len) {
    static char err[240];
    tc_lua_p8 = 1;
    tc_lua_nilcall = nilcall;
    tc_lua_parse_note = parse_note;
    nseen_errors = 0;
    soft_errors = 0;
    p8_running = 0;
    p8_reset();
    p8_draw_open(L);
    p8_nil_open(L);
    find_all_loops(src, len);
    lua_pushcfunction(L, all_note);
    lua_setglobal(L, "_all_note");
    parts_loaded = 0;
    lua_pushcfunction(L, l_part);
    lua_setglobal(L, "_part");
    lua_pushcfunction(L, l_api_same);
    lua_setglobal(L, "_api_same");
    lua_pushcfunction(L, l_api_set);
    lua_setglobal(L, "_api_set");
    n_api = 0;
    lua_pushglobaltable(L);
    luaL_setfuncs(L, p8_math_funcs, 0);
    luaL_setfuncs(L, p8_sys_funcs, 0);
    p8_ext_open(L);
    p8_gfx_open(L);
    set_int(L, "SCREEN_W", tc_phys_w()); set_int(L, "SCREEN_H", tc_phys_h());
    lua_pop(L, 1);
    lua_getglobal(L, LUA_MATHLIBNAME);
    lua_pushcfunction(L, p8_std_random);
    lua_setfield(L, -2, "random");
    lua_pushcfunction(L, p8_std_randomseed);
    lua_setfield(L, -2, "randomseed");
    lua_pop(L, 1);
    if (load_stripped(L, p8_prelude_z) != LUA_OK || lua_pcall(L, 0, 0, 0) != LUA_OK) {
        snprintf(err, sizeof err, "API prelude: %s", lua_tostring(L, -1));
        return err;
    }
    return NULL;
}

static int is_function(lua_State *L, const char *name) {
    lua_getglobal(L, name);
    int ok = lua_isfunction(L, -1);
    lua_pop(L, 1);
    return ok;
}

const char *tc_p8_resolve(lua_State *L) {
    int update = is_function(L, "_update60") || is_function(L, "_update") || is_function(L, "update");
    int draw = is_function(L, "_draw") || is_function(L, "draw") || is_function(L, "TIC");
    if (!update && !draw && !tc_p8_loop_alive()) return "the program must define _update() and/or _draw() (and may define _init())";
    fps = is_function(L, "_update60") ? 60 : 30;
    return NULL;
}

int tc_p8_fps(void) { return fps; }
void tc_p8_start(void) { p8_running = 1; }

static int error_is_new(const char *callback, const char *msg) {
    uint32_t h = 2166136261u;
    for (const char *p = callback; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    h = (h ^ ':') * 16777619u;
    for (const char *p = msg; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    for (int i = 0; i < nseen_errors; i++) if (seen_errors[i] == h) return 0;
    if (nseen_errors == (int)(sizeof seen_errors / sizeof seen_errors[0])) return 0;
    seen_errors[nseen_errors++] = h;
    return 1;
}

int tc_p8_soft_error_count(void) { return soft_errors; }
const char *tc_p8_soft_error_text(void) { return soft_errors ? last_soft : NULL; }

static void log_traceback(const char *msg) {
    const char *t = msg ? strstr(msg, "\nstack traceback:\n") : NULL;
    if (!t) return;
    t += 18;
    p8_log("  called from:");
    for (int n = 0; *t && n < 6; n++) {
        const char *e = strchr(t, '\n');
        size_t w = e ? (size_t)(e - t) : strlen(t);
        while (w && (t[0] == '\t' || t[0] == ' ')) { t++; w--; }
        p8_log("    %.*s", (int)(w > 100 ? 100 : w), t);
        if (!e) break;
        t = e + 1;
    }
}

void tc_p8_soft_error(const char *callback, const char *msg, const char *src, uint32_t len) {
    soft_errors++;
    char first[200];
    size_t n = 0;
    for (; msg && msg[n] && msg[n] != '\n' && n < sizeof first - 1; n++) first[n] = msg[n];
    first[n] = 0;
    memcpy(last_soft, first, n + 1);
    p8_mark_on();
    if (!error_is_new(callback, first)) return;
    if (!strcmp(callback, "init")) p8_log("_init stopped: %s", first);
    else p8_log("error in _%s, frame skipped: %s", callback, first);
    int line = 0;
    if (!strncmp(first, "prog:", 5)) for (const char *p = first + 5; *p >= '0' && *p <= '9'; p++) line = line * 10 + (*p - '0');
    if (line < 1 || !src) { log_traceback(msg); return; }      /* There is no source text when the program code occupies the pool (run_lua.c). */
    const char *s = src, *end = src + len;
    for (int l = 1; l < line && s < end; l++) { while (s < end && *s != '\n') s++; if (s < end) s++; }
    while (s < end && (*s == ' ' || *s == '\t')) s++;
    int w = 0;
    while (s + w < end && s[w] != '\n' && s[w] != '\r' && w < 100) w++;
    p8_log("  line %d: %.*s", line, w, s);
    log_traceback(msg);
}

void tc_p8_frame_end(void) { p8_draw_mark(); }

