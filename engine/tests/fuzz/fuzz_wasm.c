/* Fuzzes a cart's WASM module. With -DFUZZ_WASM_GEN, the input bytes drive a generator of valid modules. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arena.h"
#include "run.h"
#include "tc.h"
#include "fuzz.h"
#include "wasm_check.h"
#include "m3_env.h"
#include "m3_compile.h"
#include "m3_exec_defs.h"

enum { STEPS = 1000, OPS_MAX = 400000 };
extern uint32_t m3_ops;
extern int32_t m3_fuel;

void tc_host_save_store(const uint8_t *b, int n) { (void)b; (void)n; }
void tc_host_save_load(uint8_t *b, int n) { (void)b; (void)n; }

#ifdef FUZZ_WASM_GEN
#include "fuzz_wasm_gen.h"
#endif

#ifndef TC_WASM_FUEL
#define TC_WASM_FUEL 20000
#endif

static void all_functions(const uint8_t *data, size_t len) {
    enum { ARGS = 64 };
    if (tc_wasm_check(data, (uint32_t)len)) return;
    static const uint64_t numbers[4] = { 0, 1, 0x7FFFFFF0, 0x3FF0000040000000u };
    IM3Environment env = m3_NewEnvironment();
    IM3Runtime rt = m3_NewRuntime(env, 64 * 1024, NULL);
    IM3Module mod = NULL;
    M3Result r = m3_ParseModule(env, &mod, data, (uint32_t)len);
    if (!r && (r = m3_LoadModule(rt, mod))) m3_FreeModule(mod);
    if (getenv("FUZZ_SAY")) fprintf(stderr, "load: %s\n", r ? r : "ok");
    if (!r) {
        m3_fuel = TC_WASM_FUEL;
        m3_stack_floor = (uintptr_t)__builtin_frame_address(0) - 512 * 1024;
        r = m3_RunStart(mod);
        if (getenv("FUZZ_SAY")) fprintf(stderr, "start: %s\n", r ? r : "ok");
        for (uint32_t i = 0; i < mod->numFunctions && i < 2000; i++) {
            IM3Function f = &mod->functions[i];
            if (!f->wasm) continue;
            r = f->compiled ? NULL : CompileFunction(f);
            if (getenv("FUZZ_SAY")) fprintf(stderr, "compile %u: %s\n", i, r ? r : "ok");
            if (r || f->funcType->numArgs > ARGS) continue;
            const void *args[ARGS];
            for (int k = 0; k < ARGS; k++) args[k] = &numbers[(k + i) & 3];
            m3_fuel = TC_WASM_FUEL;
            r = m3_Call(f, f->funcType->numArgs, args);
            if (getenv("FUZZ_SAY")) fprintf(stderr, "call %u: %s\n", i, r ? r : "ok");
        }
    }
    m3_FreeRuntime(rt);
    m3_FreeEnvironment(env);
}

void fuzz_one(const uint8_t *data, size_t len) {
#ifdef FUZZ_WASM_GEN
    static uint8_t module[1 << 18];
    len = gen_module(data, len, module, sizeof module);
    data = fuzz_copy(module, len);
    const char *const wrong = tc_wasm_check(data, (uint32_t)len);
    if (getenv("FUZZ_SAVE")) { FILE *f = fopen(getenv("FUZZ_SAVE"), "wb"); fwrite(data, 1, len, f); fclose(f); }
    if (wrong) fprintf(stderr, "%s\n", wrong);
    FUZZ_CHECK(!wrong);
#endif
    static uint32_t now;
    const uint32_t from = m3_ops;
    if (!now) { now = 1000; setvbuf(stdout, NULL, _IOFBF, 1 << 16); }
    tc_set_program_id("fuzz");
    if (!tc_run_wasm(data, (uint32_t)len)) {
        static const uint8_t body[64] = "Data for the program";
        uint8_t *cart = fuzz_copy(body, sizeof body);
        tc_run_wasm_data(cart, sizeof body);
        fuzz_free(cart);
        for (int i = 0; i < STEPS && !tc_run_error() && m3_ops - from < OPS_MAX; i++) {
            tc_set_buttons((uint32_t)i * 0x9E3779B1u >> 22);
            tc_advance(now += 20);
        }
    }
    tc_wasm_unload();
    tc_arena_release();
    all_functions(data, len);
#ifdef FUZZ_WASM_GEN
    fuzz_free((void *)data);
#endif
}
