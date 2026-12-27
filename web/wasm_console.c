#include <stdlib.h>
#include "console.h"

#define EXPORT(n) __attribute__((export_name(n)))
#define IMPORT(n) __attribute__((import_module("env"), import_name(n)))

IMPORT("js_con_read") int js_con_read(const char *name);                 /* Length of the named source, -1 when unknown. */
IMPORT("js_con_take") void js_con_take(uint8_t *dst);
IMPORT("js_con_write") int js_con_write(const char *name, const uint8_t *data, uint32_t n, const char *kind);
IMPORT("js_con_log") int js_con_log(char *dst, int cap);
IMPORT("js_con_page") int js_con_page(char *dst, int cap);               /* the page address without query and fragment */

static int read_src(const char *name, Buf *out) {
    int n = js_con_read(name);
    if (n < 0) return -1;
    buf_put(out, "", 0);
    uint8_t *tmp = malloc((size_t)n + 1);
    js_con_take(tmp);
    buf_put(out, tmp, (size_t)n);
    free(tmp);
    return 0;
}
static int write_out(const char *name, const void *d, size_t n, const char *kind) { return js_con_write(name, d, (uint32_t)n, kind); }
static void log_take(Buf *out) {
    char chunk[4096];
    int n;
    while ((n = js_con_log(chunk, sizeof chunk)) > 0) buf_put(out, chunk, (size_t)n);
}
static const char *page_url(void) {
    static char url[512];
    url[js_con_page(url, sizeof url - 1)] = 0;
    return url;
}

static Buf result;
EXPORT("con_start") void wasm_con_start(void) {
    ConHost h = {read_src, write_out, log_take, page_url};
    con_init(&h);
}
/* The host writes a NUL-terminated command into con_alloc(n) memory and calls con_run. The answer text is valid until the next call. */
EXPORT("con_alloc") char *wasm_con_alloc(uint32_t n) { return malloc(n); }
EXPORT("con_free") void wasm_con_free(char *p) { free(p); }
EXPORT("con_run") const char *wasm_con_run(const char *cmds) {
    buf_free(&result);
    con_exec(cmds, &result);
    buf_put(&result, "", 0);
    return (const char *)result.p;
}
EXPORT("con_verdict") const char *wasm_con_verdict(void) {
    buf_free(&result);
    con_verdict(&result);
    buf_put(&result, "", 0);
    return (const char *)result.p;
}
EXPORT("con_live") int wasm_con_live(uint32_t dt_ms, uint32_t mask) { return con_live(dt_ms, mask); }
EXPORT("con_frame") int wasm_con_frame(void) { return con_frame(); }
/* Reads for the watch list and the text view of the page. The read is not recorded and changes nothing. */
EXPORT("con_probe") const char *wasm_con_probe(const char *expr) {
    buf_free(&result);
    con_peek(expr, &result);
    buf_put(&result, "", 0);
    return (const char *)result.p;
}
EXPORT("con_view") const char *wasm_con_view(const char *arg) {
    buf_free(&result);
    con_screen(arg, &result);
    buf_put(&result, "", 0);
    return (const char *)result.p;
}
EXPORT("con_detach") void wasm_con_detach(void) { con.loaded = 0; }
