/* run_lua.c - Lua 5.4 runtime: loads a text program and calls its global init/update/draw. */
#include "run.h"
#include "gray.h"
#include "arena.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lua_glue.h"
#include "lua_array.h"
#include "lua_blob.h"
#include "lua_p8.h"
#include "lua_sheet.h"
#include "sheet.h"
#include "lua_algo.h"
#include "algo_cost.h"
#include "lua_cols.h"
#include "lua_grid.h"
#include "lua_scene3.h"
#include "fx.h"
#include "lualib.h"
#include "p8.h"
#include "p8_c.h"
#include "help.h"
#include "lstate.h"
#include "lobject.h"
#include "lmem.h"
#include "llex.h"
#include "lgc.h"
#include "ltable.h"
#include "tprof.h"
#include "lua_cost.h"

/* Instruction budget per callback, string matching included. An empty budget raises on every instruction, also in pcall. A hang guard only. */
#define TC_LUA_BUDGET 2000000
#define TC_LUA_HOOK_STEP 1000

long tc_lua_fuel;

static lua_State *L;
__attribute__((weak)) uint8_t *tc_arena_pool(int program);
extern const char *tc_lua_code_lo, *tc_lua_code_hi;
extern void (*tc_lua_closed)(lua_State *L, Proto *f);
static uint8_t *code_text_lo, *code_text_hi;
static int code_on;                         /* 1 for a program, 0 for the shell. The receiver may lease the pool while the shell runs. */
static size_t mem_used, mem_cap, mem_peak;
static uint32_t mem_total;
static size_t dev_used, code_left, dev_peak, walk_sum, used_sum;   /* Device (32-bit) byte counts, not host bytes. */
uint32_t tc_lua_heap_used(void) { return (uint32_t)mem_used; }
uint32_t tc_lua_alloc_total(void) { return mem_total; }
void tc_lua_collect(void) { if (L) lua_gc(L, LUA_GCCOLLECT); }
void tc_lua_unload(void) { if (L) lua_close(L); L = NULL; tc_sheet_reset(); mem_used = 0; tc_lua_code_lo = tc_lua_code_hi = NULL; tc_lua_closed = NULL; tc_lua_strip = 0; dev_used = code_left = dev_peak = walk_sum = used_sum = 0; }

/* Idle GC steps start at GC_IDLE_FROM_PCT of the live size. This must stay below GC_PAUSE_PCT, where the automatic collector starts. */
enum { GC_IDLE_FROM_PCT = 125, GC_PAUSE_PCT = 150, GC_IDLE_FLOOR = 64 * 1024, GC_STEP_LOG2 = 8 };

static void gc_apply(void) { lua_gc(L, LUA_GCINC, GC_PAUSE_PCT, 0, GC_STEP_LOG2); }

static uint32_t step_worst_us;

uint32_t tc_lua_idle(uint32_t budget_us) {
    const uint64_t t0 = tc_host_now_us();
    if (!L || !t0) return 0;
    global_State *g = G(L);
    const uint64_t from = (uint64_t)g->GCestimate * GC_IDLE_FROM_PCT / 100;
    if (g->gcstate == GCSpause && mem_used < (from > GC_IDLE_FLOOR ? from : GC_IDLE_FLOOR)) return 0;
    uint32_t steps = 0;
    for (uint64_t at = t0; steps < TC_GC_IDLE_STEPS_MAX; ) {
        if (at - t0 + step_worst_us >= budget_us) { step_worst_us -= step_worst_us / 8; break; }
        const int ended = lua_gc(L, LUA_GCSTEP, 0);
        const uint64_t now = tc_host_now_us();
        if (now - at > step_worst_us) step_worst_us = (uint32_t)(now - at);
        at = now;
        steps++;
        if (ended) break;
    }
    return steps;
}
uint32_t tc_lua_heap_peak(void) { return (uint32_t)mem_peak; }
static const char *prog_src;
static uint32_t prog_len;

/* Full Lua message with traceback: the shared error text keeps only 400 bytes. */
static char error_detail[2048];
const char *tc_lua_error_detail(void) { return tc_run_error() && error_detail[0] ? error_detail : NULL; }
static void lua_fail(const char *msg) {
    if (!tc_run_error()) snprintf(error_detail, sizeof error_detail, "%s", msg ? msg : "?");
    tc_run_fail("lua", msg);
}

/* Block cost in the TLSF heap: 4-byte rounding and header, at least 16. Without it, small blocks fill the area far below heap_kb. */
static size_t block_cost(size_t n) { const size_t c = (n + 3u) & ~(size_t)3u; return (c < 12 ? 12 : c) + 4; }


/* Function arrays move from the Lua heap to the code window. The GC does not free them (lfunc.c). The arrays exist until the program ends. */
#define DEV64 (sizeof(void *) == 8)
static uint8_t *seg_lo, *seg_hi;
static size_t dev_limit;
static uint8_t *host_win; static size_t host_win_cap;
static void code_window(uint8_t *lo, uint8_t *hi) { tc_lua_code_lo = (const char *)lo; tc_lua_code_hi = (const char *)hi; }
static size_t dev_bytes(size_t cnt, size_t dev_sz) { return (cnt * dev_sz + 7u) & ~(size_t)7; }

static void code_move(lua_State *S, Proto *f, int deep) {
#define MOVE(arr, cnt, t, dev_sz) do { const size_t b = (((size_t)(cnt) * sizeof(t)) + 7u) & ~(size_t)7, d = dev_bytes((size_t)(cnt), dev_sz); \
        if (cnt && !((const char *)(arr) >= tc_lua_code_lo && (const char *)(arr) < tc_lua_code_hi) && (size_t)(seg_hi - seg_lo) >= b && dev_used + d <= dev_limit) { \
            memcpy(seg_lo, arr, (size_t)(cnt) * sizeof(t)); luaM_freearray(S, arr, cnt); arr = (t *)(void *)seg_lo; seg_lo += b; dev_used += d; } } while (0)
    if (deep) for (int i = 0; i < f->sizep; i++) code_move(S, f->p[i], 1);
    MOVE(f->code, f->sizecode, Instruction, 4); MOVE(f->k, f->sizek, TValue, 8); MOVE(f->lineinfo, f->sizelineinfo, ls_byte, 1); MOVE(f->abslineinfo, f->sizeabslineinfo, AbsLineInfo, 8);
    MOVE(f->upvalues, f->sizeupvalues, Upvaldesc, 8); MOVE(f->p, f->sizep, Proto *, 4);
#undef MOVE
}

static void code_closed(lua_State *S, Proto *f) { code_move(S, f, 0); }

static void code_begin(const char *src, uint32_t len) {
    code_window(NULL, NULL);
    code_text_lo = NULL;
    tc_lua_closed = NULL;
    dev_used = code_left = 0;
    if (!code_on) return;
    uint8_t *pool = tc_arena_pool ? tc_arena_pool(1) : tc_arena_blocks()->pool;
    const size_t cap = tc_board_now()->pool;
    const uint8_t *s = (const uint8_t *)src;
    size_t from = 0;
    if (s >= pool && s < pool + cap) { from = (size_t)(s - pool) + len; from = (from + 15u) & ~(size_t)7; if (from > cap) from = cap; code_text_lo = pool; code_text_hi = pool + from; }
    dev_limit = cap - from;
    if (DEV64) {
        if (host_win_cap < 2 * cap + 16) { free(host_win); host_win = malloc(2 * cap + 16); host_win_cap = host_win ? 2 * cap + 16 : 0; }
        if (!host_win) return;
        pool = host_win;
        seg_lo = pool;
        seg_hi = pool + 2 * cap;
        code_window(pool, seg_hi);
    } else {
        seg_lo = pool + from;
        seg_hi = pool + cap;
        code_window(pool, pool + cap);
    }
    tc_lua_closed = code_closed;
}

static size_t code_pending(const Proto *f) {
    size_t n = 0;
#define PEND(arr, cnt, dev_sz) if (cnt && !((const char *)(arr) >= tc_lua_code_lo && (const char *)(arr) < tc_lua_code_hi)) n += dev_bytes((size_t)(cnt), dev_sz)
    PEND(f->code, f->sizecode, 4); PEND(f->k, f->sizek, 8); PEND(f->lineinfo, f->sizelineinfo, 1); PEND(f->abslineinfo, f->sizeabslineinfo, 8);
    PEND(f->upvalues, f->sizeupvalues, 8); PEND(f->p, f->sizep, 4);
#undef PEND
    for (int i = 0; i < f->sizep; i++) n += code_pending(f->p[i]);
    return n;
}

/* Writes the arrays that did not fit over the program text. Returns 1 if the text remains readable. */
static int code_end(lua_State *S, int fn) {
    if (!code_on) return 1;
    tc_lua_closed = NULL;
    lua_rawgeti(S, LUA_REGISTRYINDEX, fn);
    Proto *f = clLvalue(s2v(S->top.p - 1))->p;
    int keeps = 1;
    if (code_text_lo && code_pending(f)) {
        dev_limit = tc_board_now()->pool;
        if (DEV64) code_move(S, f, 1);
        else {
            uint8_t *const tail_lo = seg_lo, *const tail_hi = seg_hi;
            seg_lo = code_text_lo;
            seg_hi = code_text_hi;
            code_move(S, f, 1);
            memset(seg_lo, 0, (size_t)(code_text_hi - seg_lo));      /* Zero the unused text: a hibernation snapshot leaves out zero pages (hib.h). */
            seg_lo = tail_lo;
            seg_hi = tail_hi;
            code_move(S, f, 1);
        }
        keeps = 0;
    }
    code_left = code_pending(f);
    lua_pop(S, 1);
    luaL_unref(S, LUA_REGISTRYINDEX, fn);
    return keeps;
}

void tc_lua_code_part(lua_State *S) {
    if (!tc_lua_code_hi) return;
    Proto *f = clLvalue(s2v(S->top.p - 1))->p;
    code_move(S, f, 1);
    code_left += code_pending(f);
}

uint32_t tc_lua_pool_used(void) { return (uint32_t)dev_used; }
uint32_t tc_lua_code_in_heap(void) { return (uint32_t)code_left; }
int tc_lua_dev_accounting;                   /* Set by a 64-bit host: the heap limit applies to device bytes, and the 64-bit layout may take up to twice the limit. */

static size_t dev_proto(const Proto *f) {
    size_t n = block_cost(84);
#define ARR(arr, cnt, dev_sz) if (cnt && !((const char *)(arr) >= tc_lua_code_lo && (const char *)(arr) < tc_lua_code_hi)) n += block_cost((size_t)(cnt) * dev_sz)
    ARR(f->code, f->sizecode, 4); ARR(f->k, f->sizek, 8); ARR(f->lineinfo, f->sizelineinfo, 1); ARR(f->abslineinfo, f->sizeabslineinfo, 8);
    ARR(f->upvalues, f->sizeupvalues, 8); ARR(f->p, f->sizep, 4); ARR(f->locvars, f->sizelocvars, 12);
#undef ARR
    return n;
}

static size_t dev_object(const GCObject *o) {
    switch (o->tt) {
    case LUA_VSHRSTR: return block_cost(16 + gco2ts(o)->shrlen + 1);
    case LUA_VLNGSTR: return block_cost(16 + gco2ts(o)->u.lnglen + 1);
    case LUA_VUPVAL: return block_cost(20);
    case LUA_VLCL: return block_cost(16 + 4 * (size_t)gco2lcl(o)->nupvalues);
    case LUA_VCCL: return block_cost(16 + 8 * (size_t)gco2ccl(o)->nupvalues);
    case LUA_VUSERDATA: return block_cost(24 + 8 * (size_t)gco2u(o)->nuvalue + gco2u(o)->len);
    case LUA_VPROTO: return dev_proto(gco2p(o));
    case LUA_VTABLE: {
        const Table *t = gco2t(o);
        size_t n = block_cost(32);
        if (t->array) n += block_cost((size_t)luaH_realasize(t) * 8);
        if (!isdummy(t)) n += block_cost((size_t)sizenode(t) * 16);
        return n;
    }
    case LUA_VTHREAD: {
        const lua_State *th = gco2th(o);
        size_t n = block_cost(116) + block_cost(((size_t)stacksize(th) + EXTRA_STACK) * 8);
        for (const CallInfo *ci = th->base_ci.next; ci; ci = ci->next) n += block_cost(36);
        return n + block_cost(36);
    }
    default: return 0;
    }
}

uint32_t tc_lua_heap_device(void) {
    if (!L) return 0;
    if (!DEV64) return (uint32_t)mem_used;
    const global_State *g = G(L);
    size_t n = block_cost(720) + block_cost((size_t)g->strt.size * 4);
    const GCObject *const lists[] = {g->allgc, g->finobj, g->tobefnz, g->fixedgc};
    for (int i = 0; i < 4; i++) for (const GCObject *o = lists[i]; o; o = o->next) n += dev_object(o);
    const lua_State *main_th = g->mainthread;
    n += block_cost(((size_t)stacksize(main_th) + EXTRA_STACK) * 8);
    for (const CallInfo *ci = main_th->base_ci.next; ci; ci = ci->next) n += block_cost(36);
    return (uint32_t)n;
}
void tc_lua_heap_sample(void) {
    const size_t w = tc_lua_heap_device();
    if (!w || !mem_used) return;
    walk_sum += w; used_sum += mem_used;
    if (w > dev_peak) dev_peak = w;
}
uint32_t tc_lua_heap_device_peak(void) {
    if (!DEV64) return (uint32_t)(mem_peak + tc_arena_leased_bytes());
    const size_t scaled = used_sum ? (size_t)((double)mem_peak * (double)walk_sum / (double)used_sum) : 0;
    return (uint32_t)((scaled > dev_peak ? scaled : dev_peak) + tc_arena_leased_bytes());
}

static void *tc_alloc(void *ud, void *ptr, size_t osize, size_t nsize) {
    (void)ud;
    const size_t old_cost = ptr ? block_cost(osize) : 0;         /* With a NULL ptr, osize is a type tag. */
    if (nsize == 0) {
        free(ptr);
        mem_used -= old_cost;
        return NULL;
    }
    const size_t new_cost = block_cost(nsize);
    if (new_cost > old_cost && mem_used + (new_cost - old_cost) + tc_arena_leased_bytes() > mem_cap) return NULL;
    if (new_cost > old_cost) { tc_algo_units(TC_ALGO_HEAP_ALLOC); mem_total += (uint32_t)(new_cost - old_cost); }
    void *p = realloc(ptr, nsize);
    if (p) { mem_used = mem_used - old_cost + new_cost; if (mem_used > mem_peak) mem_peak = mem_used; }
    return p;
}

#include "api_lua.inc"

static void set_screen_globals(lua_State *S) {
    lua_pushinteger(S, tc_width());
    lua_setglobal(S, "SCREEN_W");
    lua_pushinteger(S, tc_height());
    lua_setglobal(S, "SCREEN_H");
}

static int l_screen_checked(lua_State *S) {
    int w = tc_checkint(S, 1), h = tc_checkint(S, 2), border = lua_isnoneornil(S, 3) ? 0 : tc_checkint(S, 3);
    if (border < 0 || border > 0xFFFF) return luaL_error(S, "screen(): border %d is neither a color 0..15 nor a fillp pattern (16..65535)", border);
    if (p8_screen(w, h, border))
        return luaL_error(S, "screen(%d, %d) does not fit this display (%d x %d, no downscaling): ask for a smaller size, or none to use the whole display",
                          w, h, tc_phys_w(), tc_game_h());
    set_screen_globals(S);
    lua_pushinteger(S, 0);
    return 1;
}

static int traceback(lua_State *S) {
    const char *m = lua_tostring(S, 1);
    luaL_traceback(S, S, m ? m : "error object is not a string", 1);
    return 1;
}

void (*tc_lua_probe)(lua_State *S, lua_Debug *ar);
void (*tc_lua_wrap)(lua_State *S);
#define HOOK_EVENTS (LUA_MASKCOUNT | (tc_lua_probe ? LUA_MASKCALL | LUA_MASKRET : 0))

static void budget_hook(lua_State *S, lua_Debug *ar) {
    if (tc_lua_probe) tc_lua_probe(S, ar);
    if (ar->event != LUA_HOOKCOUNT) return;
    T9_PROF_SAMPLE(S, ar);
    tc_lua_fuel -= TC_LUA_HOOK_STEP;
    if (tc_lua_fuel >= 0) return;
    lua_sethook(S, budget_hook, HOOK_EVENTS, 1);
    luaL_error(S, "program used up its time budget (%d VM instructions in one call)", TC_LUA_BUDGET);
}

static void start_count(void) {
#ifdef TC_LUA_OPCOUNT
    tc_lua_cost_reset();
#endif
}

static uint32_t spent_ops(uint32_t partial) {
#ifdef TC_LUA_OPCOUNT
    (void)partial;
    return tc_lua_cost_take();
#else
    return (uint32_t)(TC_LUA_BUDGET - tc_lua_fuel) + partial;
#endif
}

static void refill_budget(void) {
    start_count();
    tc_lua_fuel = TC_LUA_BUDGET;
    lua_sethook(L, budget_hook, HOOK_EVENTS, TC_LUA_HOOK_STEP);
}

static void prep_thread(lua_State *co) {
    start_count();
    tc_lua_fuel = TC_LUA_BUDGET;
    lua_sethook(co, budget_hook, HOOK_EVENTS, TC_LUA_HOOK_STEP);
}

static void loop_step(void) {
    if (!L || tc_run_error() || !tc_p8_loop_alive()) return;
    const char *err = tc_p8_loop_step(L, prep_thread);
    if (tc_lua_fuel >= 0) tc_chip_acc.lua_ops += spent_ops(0);
    if (err) tc_p8_soft_error("draw", err, prog_src, prog_len);
    lua_settop(L, 0);
}

static int menu_item_cb(int slot, int buttons) {
    int keep = 0;
    if (!L || tc_run_error()) return 0;
    lua_pushcfunction(L, traceback);
    lua_getglobal(L, "__menu");
    lua_pushinteger(L, slot);
    lua_pushinteger(L, buttons);
    refill_budget();
    if (lua_pcall(L, 2, 1, -4) == LUA_OK) keep = lua_toboolean(L, -1);
    else tc_p8_soft_error("menuitem", lua_tostring(L, -1), prog_src, prog_len);
    lua_settop(L, 0);
    return keep;
}

static void call_global(const char *name) {
    if (!L || tc_run_error()) return;
    char entry[16];
    snprintf(entry, sizeof entry, "__%s", name);
    lua_pushcfunction(L, traceback);
    lua_getglobal(L, entry);
    refill_budget();
    T9_PROF_LUA_BEGIN();
    int ok = lua_pcall(L, 0, 0, -2) == LUA_OK;
    if (tc_lua_fuel >= 0) tc_chip_acc.lua_ops += spent_ops((uint32_t)(TC_LUA_HOOK_STEP - L->hookcount));
    if (!ok) tc_p8_soft_error(name, lua_tostring(L, -1), prog_src, prog_len);
    lua_settop(L, 0);
}

static void lua_init(void) {
    tc_set_fps(tc_p8_fps());
    tc_p8_start();
    call_global("init");
    if (L && !tc_run_error()) tc_p8_api(L, 1);
}
static void lua_update(void) {
    if (tc_run_error()) tc_run_error_update();
    else if (!tc_fx_update()) call_global("update");   /* Hit-stop (freeze) skips the program's update. The core sequencer continues to play music. */
}
static void lua_draw(void) {
    if (tc_run_error()) tc_run_draw_error();
    else {
        call_global("draw");
        loop_step();
    }
    tc_gray_show();                            /* Must run before the effects below, which work on the frame bits. */
    if (tc_run_error()) tc_run_draw_error();
    else {
        tc_fx_draw();
        tc_p8_frame_end();
    }
}
static void lua_sleep(void) {                  /* Before hibernation: calls _sleep, then runs a full GC so that freed memory becomes free pages in the snapshot. */
    call_global("sleep");
    if (L && !tc_run_error()) lua_gc(L, LUA_GCCOLLECT, 0);
}
static const tc_program lua_program = { lua_init, lua_update, lua_draw };

static int fail(const char *msg) {
    lua_fail(msg);
    return tc_run_abort("lua", msg);
}

static const luaL_Reg libs[] = {
    {LUA_GNAME, luaopen_base}, {LUA_TABLIBNAME, luaopen_table}, {LUA_STRLIBNAME, luaopen_string},
    {LUA_MATHLIBNAME, luaopen_math}, {LUA_UTF8LIBNAME, luaopen_utf8}, {LUA_COLIBNAME, luaopen_coroutine},
    {NULL, NULL}
};

enum { REPAIR_SYNTAX = 1, REPAIR_ENTRY = 2 };

static char *repaired;                   /* Text of a repaired program (malloc'd). The running program reads this buffer. */
static void set_repaired(char *text) { free(repaired); repaired = text; }

static int load_text(const char *src, uint32_t len, void (*extend)(lua_State *), const uint8_t *blob_base, const tc_blob_table *blobs, int allow);

static int load_repaired(char *fix, uint32_t flen, const char *what, const char *src, uint32_t len, void (*extend)(lua_State *), const uint8_t *blob_base,
                         const tc_blob_table *blobs, int allow, int top) {
    set_repaired(fix);
    p8_log("the program did not load as written; repaired: %s", what);
    int r = load_text(fix, flen, extend, blob_base, blobs, allow);
    if (r != 0 && top) {   /* Only the outermost attempt reloads the original: set_repaired frees the src of a nested attempt. */
        set_repaired(NULL);
        r = load_text(src, len, extend, blob_base, blobs, 0);
    }
    return r;
}

/* `-- debug: names` in the first comment lines keeps names of locals and upvalues for error messages. Line numbers are always kept. */
static int keeps_names(const char *src, uint32_t len) {
    const char *p = src, *end = src + len;
    while (p < end) {
        const char *e = memchr(p, '\n', (size_t)(end - p));
        if (!e) e = end;
        if (e - p < 2 || p[0] != '-' || p[1] != '-') return 0;
        for (const char *q = p + 2; q + 12 <= e; q++)
            if (!memcmp(q, "debug: names", 12) && (q == p + 2 || q[-1] == ' ')) return 1;
        p = e < end ? e + 1 : end;
    }
    return 0;
}

static int load_text(const char *src, uint32_t len, void (*extend)(lua_State *), const uint8_t *blob_base, const tc_blob_table *blobs, int allow) {
    tc_lua_unload();
    tc_wasm_unload();
    tc_arena_release();
    tc_p8_loop_forget();
    tc_run_clear_error();
    tc_run_apply_start_screen();
    error_detail[0] = 0;
    mem_used = mem_peak = dev_peak = walk_sum = used_sum = mem_total = 0;
    tc_menu_clear();
    tc_menu_item_hook = NULL;
    mem_cap = tc_lua_dev_accounting && DEV64 ? 2 * (size_t)tc_lua_mem_cap : tc_lua_mem_cap;
    L = lua_newstate(tc_alloc, NULL);
    if (!L) return fail("not enough memory");
    step_worst_us = 0;
    gc_apply();
    for (const luaL_Reg *l = libs; l->func; l++) {
        luaL_requiref(L, l->name, l->func, 1);
        lua_pop(L, 1);
    }
    for (const char *const *n = (const char *const[]){"dofile", "loadfile", "load", NULL}; *n; n++) {
        lua_pushnil(L);
        lua_setglobal(L, *n);
    }
    lua_getglobal(L, LUA_STRLIBNAME);
    lua_pushnil(L);
    lua_setfield(L, -2, "dump");
    lua_pop(L, 1);
    lua_getglobal(L, LUA_MATHLIBNAME);   /* Programs use rnd(): one generator and one seed, with the same results on every target. */
    for (const char *const *n = (const char *const[]){"random", "randomseed", NULL}; *n; n++) {
        lua_pushnil(L);
        lua_setfield(L, -2, *n);
    }
    lua_pop(L, 1);
    lua_pushglobaltable(L);
    luaL_setfuncs(L, api_funcs, 0);
    for (const api_const *c = api_consts; c->name; c++) {
        lua_pushinteger(L, c->value);
        lua_setfield(L, -2, c->name);
    }
    lua_pushcfunction(L, l_screen_checked);
    lua_setfield(L, -2, "screen");
    lua_pop(L, 1);
    tc_blob_open(L, blob_base, blobs);
    tc_array_open(L);
    tc_fx_open(L);                       /* Must come before the prelude, which builds tween, transition and the title screens on these functions. */
    tc_fx_reset();
    if (extend) extend(L);
    prog_src = src;
    prog_len = len;
    refill_budget();
    const char *bad = tc_p8_open(L, src, len);
    if (bad) return fail(bad);
    set_screen_globals(L);               /* Must follow tc_p8_open, which sets these globals from the largest screen. */
    tc_sheet_open(L);                    /* Must follow tc_p8_open: replaces the stubs of the sheet functions. */
    tc_algo_open(L);                     /* Must come after the array and sheet functions. */
    tc_cols_open(L);
    tc_scene3_open(L);
    tc_grid_open(L);
    if (tc_lua_wrap) tc_lua_wrap(L);      /* The tc_p8_api call below counts the host's wrappers as engine functions. */
    tc_p8_api(L, 0);
    tc_lua_strip = !keeps_names(src, len);
    code_begin(src, len);
    const int loaded = luaL_loadbufferx(L, src, len, "=prog", "t");
    if (loaded != LUA_OK) {
        uint32_t flen;
        const char *what;
        char *fix = (allow & REPAIR_SYNTAX) ? tc_p8_repair_syntax(L, src, len, &flen, &what) : NULL;
        if (fix) return load_repaired(fix, flen, what, src, len, extend, blob_base, blobs, allow & ~REPAIR_SYNTAX, allow == (REPAIR_SYNTAX | REPAIR_ENTRY));
        return fail(lua_tostring(L, -1));
    }
    const int main_ref = code_on ? (lua_pushvalue(L, -1), luaL_ref(L, LUA_REGISTRYINDEX)) : LUA_NOREF;
    refill_budget();                     /* The top-level code runs as a coroutine, so flip() in a top-level loop can suspend the code. */
    const char *err = tc_p8_run_top(L, prep_thread);
    if (err) return fail(err);
    tc_menu_item_hook = menu_item_cb;
    tc_p8_api(L, 1);
    lua_settop(L, 0);
    const char *entry_bad = tc_p8_resolve(L);
    uint32_t flen;
    char *fix = entry_bad && (allow & REPAIR_ENTRY) ? tc_p8_repair_entry(src, len, &flen) : NULL;
    if (fix) return load_repaired(fix, flen, "`local function _update/_draw` is global", src, len, extend, blob_base, blobs, allow & ~REPAIR_ENTRY, allow == (REPAIR_SYNTAX | REPAIR_ENTRY));
    if (entry_bad) return fail(entry_bad);
    if (main_ref != LUA_NOREF && !code_end(L, main_ref)) { prog_src = NULL; prog_len = 0; }
    tc_run(&lua_program);
    tc_run_sleep(lua_sleep);
    return tc_run_error() ? -1 : 0;
}

static int load_lua(const char *src, uint32_t len, void (*extend)(lua_State *), const uint8_t *blob_base, const tc_blob_table *blobs, int code) {
    code_on = code;
    set_repaired(NULL);
    tc_help_begin(src, len);
    for (uint32_t i = 0; blobs && i < blobs->count; i++) {
        const tc_blob *b = &blobs->blob[i];
        if (b->name_len > 4 && !memcmp(b->name + b->name_len - 4, ".lua", 4)) tc_help_scan((const char *)blob_base + b->off, b->len);
    }
    return load_text(src, len, extend, blob_base, blobs, REPAIR_SYNTAX | REPAIR_ENTRY);
}

static int lua_again(const void *src, uint32_t len) { return tc_run_lua(src, len); }

int tc_run_lua_ext(const char *src, uint32_t len, void (*extend)(struct lua_State *)) { return load_lua(src, len, extend, NULL, NULL, 1); }

int tc_run_lua_shell(const char *src, uint32_t len, void (*extend)(struct lua_State *)) { return load_lua(src, len, extend, NULL, NULL, 0); }

int tc_run_lua_data(const char *src, uint32_t len, const uint8_t *base, const tc_blob_table *table) { return load_lua(src, len, NULL, base, table, 1); }

int tc_run_lua(const char *src, uint32_t len) {
    int r = load_lua(src, len, NULL, NULL, NULL, 1);
    tc_restart_note(lua_again, src, len);
    return r;
}
