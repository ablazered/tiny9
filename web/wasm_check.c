/* `tiny9 check` for the web page, exported to run in a Worker with a separate copy of engine.wasm. */
#include <stdlib.h>
#include "tinyk.h"

#define EXPORT(n) __attribute__((export_name(n)))
#define IMPORT(n) __attribute__((import_module("env"), import_name(n)))
IMPORT("js_con_log") int js_con_log(char *dst, int cap);

void sim_fresh_saves(void) {}                 /* A new Worker has empty save hooks, so there is nothing to reset. */
static void take_log(Buf *out, void *ctx) {
    char chunk[4096];
    int n;
    (void)ctx;
    while ((n = js_con_log(chunk, sizeof chunk)) > 0) buf_put(out, chunk, (size_t)n);
}

static Buf answer;
static int found[2];
/* Copy the game file and the NUL-terminated profile id into chk_alloc(n) memory, then call chk_run. The answer stays valid until the next call. */
EXPORT("chk_alloc") char *wasm_chk_alloc(uint32_t n) { return malloc(n); }
EXPORT("chk_run") const char *wasm_chk_run(const uint8_t *file, uint32_t len, const char *profile) {
    buf_free(&answer);
    if (check_game(file, len, profile, take_log, NULL, &answer, found) < 0) { buf_str(&answer, "unknown profile"); found[0] = 1; found[1] = 0; buf_put(&answer, "", 1); }
    return (const char *)answer.p;
}
EXPORT("chk_problems") int wasm_chk_problems(void) { return found[0]; }
EXPORT("chk_warnings") int wasm_chk_warnings(void) { return found[1]; }
