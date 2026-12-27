#include "run.h"
#include "arena.h"
#include "gray.h"
#include "help.h"
#include "wasm_check.h"
#include <stdio.h>
#include <string.h>
#include "wasm3.h"
#include "m3_exec_defs.h"
#include "m3_env.h"

#define TC_WASM_STACK (64 * 1024)
#define TC_WASM_MAX_MODULE (512 * 1024)  /* Bytes. The real limit is the board's heap_kb. */
/* Loop iterations and function entries allowed per call, a guard against a hang (patched m3_exec.h). */
#ifndef TC_WASM_FUEL
#define TC_WASM_FUEL 1000000
#endif

int32_t m3_fuel;
uint32_t m3_ops;
static uint32_t ops_counted;
/* wasm3 uses a native frame per call and loop. The firmware sets m3_stack_floor, other builds allow NATIVE_STACK below the caller. */
#define NATIVE_STACK (512 * 1024)
static void refuel(void) {
    m3_fuel = TC_WASM_FUEL;
#if !defined(__wasm__)
    static int ours;
    if (ours || !m3_stack_floor) { m3_stack_floor = (uintptr_t)__builtin_frame_address(0) - NATIVE_STACK; ours = 1; }
#endif
}
static void count_ops(void) { tc_chip_acc.wasm_ops += m3_ops - ops_counted; ops_counted = m3_ops; }

#include "p8_c.h"
#include "fx.h"
#include "api_wasm.inc"

static IM3Environment env;
static IM3Runtime rt;
static IM3Function fn_init, fn_update, fn_draw, fn_sleep;

/* Programs exporting `run` (built with binaryen's asyncify, wasm-opt --asyncify) unwind in flip(). flip_data() returns the save area { i32 start, i32 end, bytes }. */
extern void *m3_nested_stack;
enum { CO_NONE, CO_RUNNING, CO_UNWINDING, CO_SUSPENDED, CO_REWINDING, CO_DONE };
static int co;
static IM3Function fn_run, fn_unwind, fn_stop_unwind, fn_rewind, fn_stop_rewind;
static uint32_t flip_data;

static void report(M3Result r) {
    if (r == m3Err_trapAbort && m3_fuel < 0) {
        tc_run_fail("wasm", "program used up its time budget in one call");
        return;
    }
    M3ErrorInfo info;
    m3_GetErrorInfo(rt, &info);
    char msg[400];
    int n = snprintf(msg, sizeof msg, "%s", info.message && info.message[0] ? info.message : r);
    IM3BacktraceInfo bt = m3_GetBacktrace(rt);
    int calls = 0;
    for (IM3BacktraceFrame f = bt ? bt->frames : NULL; f && f != M3_BACKTRACE_TRUNCATED && calls < 6 && n < (int)sizeof msg - 1; f = f->next, calls++) {
        const char *name = m3_GetFunctionName(f->function);
        n += snprintf(msg + n, sizeof msg - (size_t)n, "\n  called from %s (module offset 0x%x)", name ? name : "<unnamed>", (unsigned)f->moduleOffset);
    }
    tc_run_fail("wasm", msg);
}

static void call(IM3Function f) {
    if (!f || tc_run_error()) return;
    refuel();
    M3Result r = m3_Call(f, 0, NULL);
    count_ops();
    if (r) report(r);
}

/* call_i32 reads one i32 result into an int32_t. Any other signature can write past the variable. */
static int is_i32_result(IM3Function f) { return m3_GetArgCount(f) == 0 && m3_GetRetCount(f) == 1 && m3_GetRetType(f, 0) == c_m3Type_i32; }

static int is_i32_to_i32(IM3Function f) {
    return m3_GetArgCount(f) == 1 && m3_GetArgType(f, 0) == c_m3Type_i32
        && m3_GetRetCount(f) == 1 && m3_GetRetType(f, 0) == c_m3Type_i32;
}

static M3Result call_i32(IM3Function f, int has_arg, uint32_t arg, int32_t *ret) {
    const void *args[1] = { &arg };
    const void *rets[1] = { ret };
    refuel();
    M3Result r = m3_Call(f, has_arg, args);
    return r ? r : m3_GetResults(f, 1, rets);
}

static M3Result call_data(IM3Function f) {
    const void *args[1] = { &flip_data };
    return m3_Call(f, 1, args);
}

static m3ApiRawFunction(w_flip) {
    (void)runtime; (void)_ctx; (void)_mem;
    void *outer = m3_nested_stack;
    m3_nested_stack = (uint64_t *)_sp + 16;
    M3Result r;
    if (co == CO_REWINDING) { r = m3_Call(fn_stop_rewind, 0, NULL); co = CO_RUNNING; }
    else { r = call_data(fn_unwind); co = CO_UNWINDING; }
    m3_nested_stack = outer;
    if (r) return r;
    m3ApiSuccess()
}

static void co_resume(void) {
    if (co == CO_DONE) return;
    refuel();
    if (co == CO_SUSPENDED) {
        M3Result r = m3_Call(fn_stop_unwind, 0, NULL);
        if (!r) r = call_data(fn_rewind);
        if (r) { report(r); return; }
        co = CO_REWINDING;
    } else co = CO_RUNNING;
    M3Result r = m3_Call(fn_run, 0, NULL);
    count_ops();
    if (r) { report(r); return; }
    co = co == CO_UNWINDING ? CO_SUSPENDED : CO_DONE;
}

static void wasm_init(void) { call(fn_init); }
static void wasm_update(void) {
    if (tc_run_error()) tc_run_error_update();
    else {
        tc_timer_tick();
        if (co) co_resume(); else call(fn_update);
    }
}
static void wasm_draw(void) {
    if (!tc_run_error()) call(fn_draw);
    if (tc_run_error()) tc_run_draw_error();
}
static void wasm_sleep(void) { call(fn_sleep); }
static const tc_program wasm_program = { wasm_init, wasm_update, wasm_draw };

static int fail(const char *msg) { return tc_run_abort("wasm", msg); }

#include "run_wasm_host.inc"

static void release(void) {
    native_release();
    tc_chip_machine_code(0);
    if (rt) m3_FreeRuntime(rt);
    if (env) m3_FreeEnvironment(env);
    rt = NULL;
    env = NULL;
    fn_init = fn_update = fn_draw = fn_sleep = fn_run = NULL;
    co = CO_NONE;
}

void tc_wasm_unload(void) { release(); }
uint32_t tc_wasm_memory_bytes(void) { return native ? tc_host_wasm_memory() : rt ? rt->memory.numPages * 65536u : 0; }
void tc_wasm_memory_limit(uint32_t bytes) {
    if (native) tc_host_wasm_memory_limit(bytes);
    else if (rt && rt->memory.maxPages > bytes / 65536 && rt->memory.numPages <= bytes / 65536) rt->memory.maxPages = bytes / 65536;
}

static void begin_program(void) {
    tc_menu_clear();
    tc_help_begin(NULL, 0);
    tc_run_apply_start_screen();
    p8_draw_reset();
    tc_timer_reset();
}

static int load_wasm(const uint8_t *bin, uint32_t len) {
    release();
    tc_lua_unload();
    tc_arena_release();
    tc_run_clear_error();
    const int fits = tc_board_now()->wasm && len <= TC_WASM_MAX_MODULE;
    int kind = fits ? native_load(bin, len, traits_next) : 0;
    tc_chip_machine_code(!kind && traits_next & TC_WASM_HEAVY);
    tc_program_fast(tc_host_wasm_fast(kind != 0));
    if (!kind && !bin) return 1;         /* The machine code does not run here. The launch unpacks the module and returns to this function. */
    traits_next = 0;
    begin_program();
    if (!tc_board_now()->wasm) return fail("WASM-программы не запускаются на этом устройстве (нет памяти под wasm3)");
    if (len > TC_WASM_MAX_MODULE) return fail("module is larger than 512 KB");
    if (kind) { native_run(kind); return tc_run_error() ? -1 : 0; }
    const char *const wrong = tc_wasm_check(bin, len);
    if (wrong) return fail(wrong);
    env = m3_NewEnvironment();
    if (env) rt = m3_NewRuntime(env, TC_WASM_STACK, NULL);
    if (!rt) return fail("not enough memory");
    IM3Module mod;
    M3Result r = m3_ParseModule(env, &mod, bin, len);
    if (r) return fail(r);
    if ((r = m3_LoadModule(rt, mod))) {
        m3_FreeModule(mod);
        return fail(r);
    }
    if (rt->memory.numPages > tc_lua_mem_cap / 65536) {
        char msg[120];
        snprintf(msg, sizeof msg, "the program's memory (%u KB) is over the board's budget (%u KB)", (unsigned)(rt->memory.numPages * 64u), (unsigned)(tc_lua_mem_cap / 1024));
        return fail(msg);
    }
    if (rt->memory.maxPages > tc_lua_mem_cap / 65536) rt->memory.maxPages = tc_lua_mem_cap / 65536;
    for (size_t i = 0; i < sizeof api_links / sizeof api_links[0]; i++) {
        r = m3_LinkRawFunction(mod, "env", api_links[i].name, api_links[i].sig, api_links[i].fn);
        if (r && r != m3Err_functionLookupFailed) return fail(r);
    }
    r = m3_LinkRawFunction(mod, "env", "flip", "v()", w_flip);
    if (r && r != m3Err_functionLookupFailed) return fail(r);
    refuel();
    if ((r = m3_RunStart(mod))) {
        report(r);
        return tc_run_abort("wasm", "");
    }
    if (!m3_FindFunction(&fn_run, rt, "run")) {
        IM3Function data = NULL;
        refuel();
        if (m3_FindFunction(&data, rt, "flip_data") || m3_FindFunction(&fn_unwind, rt, "asyncify_start_unwind")
            || m3_FindFunction(&fn_stop_unwind, rt, "asyncify_stop_unwind") || m3_FindFunction(&fn_rewind, rt, "asyncify_start_rewind")
            || m3_FindFunction(&fn_stop_rewind, rt, "asyncify_stop_rewind") || !is_i32_result(data))
            return fail("a program with `run` needs flip_data() -> i32 and the asyncify_* exports (wasm-opt --asyncify)");
        int32_t addr = 0;
        const void *rets[1] = { &addr };
        if (m3_Call(data, 0, NULL) || m3_GetResults(data, 1, rets)) return fail("flip_data() failed");
        flip_data = (uint32_t)addr;
        co = CO_RUNNING;
        tc_run(&wasm_program);
        return tc_run_error() ? -1 : 0;
    }
    fn_run = NULL;
    m3_ResetErrorInfo(rt);
    static const char *const names[3] = { "init", "update", "draw" };
    IM3Function *const fns[3] = { &fn_init, &fn_update, &fn_draw };
    for (int i = 0; i < 3; i++) {
        refuel();
        r = m3_FindFunction(fns[i], rt, names[i]);
        if (r) {
            char msg[160];
            if (r == m3Err_functionLookupFailed) snprintf(msg, sizeof msg, "export '%s' is missing", names[i]);
            else snprintf(msg, sizeof msg, "export '%s' cannot be used: %s", names[i], r);
            return fail(msg);
        }
    }
    refuel();
    if (m3_FindFunction(&fn_sleep, rt, "sleep") || m3_GetArgCount(fn_sleep) || m3_GetRetCount(fn_sleep)) fn_sleep = NULL;
    m3_ResetErrorInfo(rt);
    tc_run(&wasm_program);
    tc_run_sleep(wasm_sleep);
    return tc_run_error() ? -1 : 0;
}

static int wasm_again(const void *bin, uint32_t len) { return tc_run_wasm(bin, len); }

int tc_run_wasm(const uint8_t *bin, uint32_t len) {
    int r = load_wasm(bin, len);
    tc_restart_note(wasm_again, bin, len);
    return r;
}

#include "run_wasm_data.inc"
