/* Test that a cart gives equal frames and memory on wasm3 and as machine code. Usage: aot_host FRAMES PROG.t9 [DATA.t9] (FRAMES 0: one update) */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tc.h"
#include "run.h"
#include "p8_c.h"
#include "fx.h"
#include "cart.h"
#include "store.h"
#include "aot.h"
#define NATIVE_EXPORT(n)
#include "api_native.inc"
#include "tc_aot.h"

int tc_aot_entry(int argc, char **argv);
static const tc_aot_api api = TC_AOT_API_FILL;
static int use_aot, dead, taken;
static const tc_aot_prog *prog;
static jmp_buf trap_jb;
static int trap_code;
static uint32_t mem_limit;

static void *h_alloc(size_t n) { return calloc(1, n ? n : 1); }
static void *h_grow(void *p, size_t old, size_t n) {
    if (n > mem_limit) return NULL;
    uint8_t *q = realloc(p, n);
    if (q) memset(q + old, 0, n - old);
    return q;
}
static void h_free(void *p) { free(p); }
static void h_trap(int code) { trap_code = code; longjmp(trap_jb, 1); }

int tc_host_aot_chip(void) { return TC_AOT_CHIP_ESP32S3; }
int tc_host_wasm_load(const uint8_t *bin, uint32_t len, int traits, uint32_t heap_bytes) {
    (void)len;
    prog = NULL;
    if (!use_aot || bin || !tc_aot_staged()) return 0;
    static tc_aot_host host;
    void *box[2];
    host = (tc_aot_host){ .abi = TC_AOT_ABI, .api_count = TC_AOT_API_COUNT, .mem_alloc = h_alloc, .mem_grow = h_grow, .mem_free = h_free, .trap = h_trap, .api = api };
    box[0] = &host; box[1] = NULL;
    mem_limit = heap_bytes;
    dead = 0;
    if (setjmp(trap_jb)) { printf("aot_host: trap %d at instantiation\n", trap_code); return 0; }
    tc_aot_entry(2, (char **)box);
    prog = box[1];
    taken = prog != NULL;
    return !prog ? 0 : traits & TC_WASM_OPENS || prog->cart_buffer ? 2 : 1;
}
void tc_host_wasm_memory_limit(uint32_t bytes) { mem_limit = bytes; }
static int guarded(int (*f)(int), int arg, int *ret) {
    if (setjmp(trap_jb)) { dead = 1; tc_run_fail("wasm", prog->fuel && *prog->fuel < 0 ? "program used up its time budget in one call" : "trapped"); return 0; }
    if (prog->fuel) *prog->fuel = TC_AOT_FUEL;
    *ret = f(arg);
    return 1;
}
static int call_call(int what) { return prog->call(what); }
static int call_start(int len) { return prog->cart_start((uint32_t)len); }
static int call_buffer(int len) { return (int)prog->cart_buffer((uint32_t)len); }
int tc_host_wasm_call(int what) { int r; if (prog && !dead) guarded(call_call, what, &r); return 0; }
int tc_host_wasm_data(const uint8_t *body, uint32_t len, int file_kind) {
    int r = 0, off;
    uint32_t size;
    if (!prog || dead || file_kind >= 0 || !prog->cart_start || (body && !prog->cart_buffer)) return TC_DATA_NO_EXPORTS;
    if (body) {
        if (!guarded(call_buffer, (int)len, &off) || !off) return TC_DATA_TOO_BIG;
        uint8_t *mem = prog->memory(&size);
        if ((uint32_t)off > size || len > size - (uint32_t)off) return TC_DATA_BAD_OFFSET;
        memcpy(mem + off, body, len);
    }
    if (!guarded(call_start, (int)len, &r)) return TC_DATA_TRAP;
    return r;
}
void tc_host_wasm_unload(void) { prog = NULL; }
uint32_t tc_host_wasm_memory(void) { uint32_t n = 0; if (prog) prog->memory(&n); return n; }

static struct { char key[TC_STORE_KEY_MAX + 1]; uint8_t *data; uint32_t len; } files[2];
static int nfiles;
void tc_host_store_list(tc_store_item_fn item) { for (int i = 0; i < nfiles; i++) item(files[i].key, TC_STORE_BUILTIN, files[i].data, files[i].data[10] | files[i].data[11] << 8, files[i].len); }
static int find(const char *key) { for (int i = 0; i < nfiles; i++) if (!strcmp(files[i].key, key)) return i; return -1; }
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) {
    int i = find(key);
    if (i < 0 || files[i].len > cap) return -1;
    memcpy(buf, files[i].data, files[i].len);
    return (int32_t)files[i].len;
}
int32_t tc_host_store_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len) {
    int i = find(key);
    if (i < 0 || off > files[i].len || len > files[i].len - off) return -1;
    memmove(buf, files[i].data + off, len);
    return (int32_t)len;
}
int tc_host_store_put(const char *key, const uint8_t *buf, uint32_t len) { (void)key; (void)buf; (void)len; return -1; }
int tc_host_store_delete(const char *key) { (void)key; return -1; }
uint32_t tc_host_store_free(void) { return 0; }
void *tc_host_arena(size_t need) { return calloc(1, need); }
void tc_host_save_load(uint8_t *buf, int len) { (void)buf; (void)len; }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

static uint8_t *slurp(const char *path, uint32_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { printf("aot_host: cannot read %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)n);
    *len = (uint32_t)fread(b, 1, (size_t)n, f);
    fclose(f);
    return b;
}
static void add(const char *path) {
    tc_cart_info ci;
    files[nfiles].data = slurp(path, &files[nfiles].len);
    if (tc_cart_parse_header(files[nfiles].data, files[nfiles].len, &ci)) { printf("aot_host: %s is not a cart\n", path); exit(2); }
    if (ci.type == TC_CART_DATA) snprintf(files[nfiles].key, sizeof files[0].key, "d/%s/%s", ci.target, ci.name);
    else snprintf(files[nfiles].key, sizeof files[0].key, "%s", ci.id);
    nfiles++;
}

int main(int argc, char **argv) {
    if (argc < 3) { printf("usage: aot_host FRAMES PROG.t9 [DATA.t9]\n"); return 2; }
    const int frames = atoi(argv[1]), n = frames ? frames : 1;
    for (int i = 2; i < argc; i++) add(argv[i]);
    const int start = nfiles - 1;
    uint32_t *hash[2] = { calloc((size_t)n, 4), calloc((size_t)n, 4) }, memory[2];
    for (int r = 0; r < 2; r++) {
        use_aot = r; taken = 0;
        if (tc_cart_launch(files[start].data, files[start].len)) { printf("aot_host: the launch failed (%s): %s\n", r ? "machine code" : "wasm3", tc_run_error() ? tc_run_error() : "-"); return 1; }
        if (r && !taken) { printf("aot_host: the machine code was not taken\n"); return 1; }
        for (int k = 0; k < n; k++) {
            tc_set_buttons(k > 5 && k % 40 < 3 ? (k % 80 < 40 ? TC_BTN_A : TC_BTN_START) : 0);
            tc_advance((uint32_t)k * 17);
            uint32_t h = 2166136261u;
            for (int i = 0; i < tc_phys_bytes(); i++) h = (h ^ tc_screen()[i]) * 16777619u;
            hash[r][k] = h;
        }
        memory[r] = tc_wasm_memory_bytes();
        if (tc_run_error()) { printf("aot_host: %s: %s\n", r ? "machine code" : "wasm3", tc_run_error()); return 1; }
    }
    for (int k = 0; k < n; k++)
        if (hash[0][k] != hash[1][k]) { printf("aot_host: frame %d differs: wasm3 %08x, machine code %08x\n", k, hash[0][k], hash[1][k]); return 1; }
    if (memory[0] != memory[1]) { printf("aot_host: memory differs: wasm3 %u bytes, machine code %u bytes\n", memory[0], memory[1]); return 1; }
    int distinct = 0;
    for (int k = 0; k < n; k++) distinct += !k || hash[0][k] != hash[0][k - 1];
    printf("aot_host: %s: %d frames with the same pictures (%d changes, last %08x), memory %u bytes in both runtimes\n", argv[2], n, distinct, hash[0][n - 1], memory[0]);
    return 0;
}
