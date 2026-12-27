/* Runs a WASM program with the browser's own WASM engine instead of wasm3. */
#include <stdlib.h>
#include <string.h>
#include "tc.h"
#include "run.h"
#include "p8_c.h"
#include "fx.h"
#include "cart.h"

#define NATIVE_EXPORT(n) __attribute__((export_name(n)))
#define IMPORT(n) __attribute__((import_module("env"), import_name(n)))
IMPORT("js_native_begin") int js_native_begin(const uint8_t *bin, uint32_t len, int traits, uint32_t heap_bytes);   /* Returns 0 if not taken, 1 if taken, 2 if taken as an emulator (the page has its own copy of the bytes). */
IMPORT("js_native_call") int js_native_call(int what);                    /* 0 init, 1 update, 2 draw */
IMPORT("js_native_data") int js_native_data(const uint8_t *body, uint32_t len, int file_kind);
IMPORT("js_native_unload") void js_native_unload(void);
IMPORT("js_native_memory") uint32_t js_native_memory(void);

#include "api_native.inc"

int tc_host_wasm_load(const uint8_t *bin, uint32_t len, int traits, uint32_t heap_bytes) { return js_native_begin(bin, len, traits, heap_bytes); }
int tc_host_wasm_call(int what) { return js_native_call(what); }
int tc_host_wasm_data(const uint8_t *body, uint32_t len, int file_kind) { return js_native_data(body, len, file_kind); }
void tc_host_wasm_unload(void) { js_native_unload(); }
uint32_t tc_host_wasm_memory(void) { return js_native_memory(); }

static uint8_t *scratch, *kept;
static uint32_t scratch_cap;
/* Buffers of one API call, copied in before the call and out after it. The memory may move when the buffer grows. */
NATIVE_EXPORT("native_scratch") uint8_t *native_scratch(uint32_t n) {
    if (n > scratch_cap) {
        uint8_t *next = realloc(scratch, n);
        if (!next) return NULL;
        scratch = next;
        scratch_cap = n;
    }
    return scratch;
}
/* Copy that the C side keeps pointers into (music_stream). Valid until the next native_keep call. native_keep(0) frees the copy. */
NATIVE_EXPORT("native_keep") uint8_t *native_keep(uint32_t n) {
    free(kept);
    return kept = n ? malloc(n) : NULL;
}
/* Gray framebuffer, separate from scratch because the engine draws into it between calls. The page copies it in and out around calls. */
NATIVE_EXPORT("native_picture") uint8_t *native_picture(uint32_t n) {
    static uint32_t cap;
    static uint8_t *picture;
    tc_gray_show();
    if (n > cap) {
        free(picture);
        picture = malloc(n);
        cap = picture ? n : 0;
    }
    return picture;
}
NATIVE_EXPORT("native_fail") void native_fail(const char *msg) { tc_run_fail("wasm", msg); }
NATIVE_EXPORT("native_unmetered") int native_unmetered(void) { return tc_chip_unmetered_kind(); }
NATIVE_EXPORT("native_pcm_underruns") uint32_t native_pcm_underruns(void) { return tc_pcm_underruns(); }
