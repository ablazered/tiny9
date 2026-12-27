/* The loader is the ESP ELF loader (components/elf_loader). */
#include <errno.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include "gray.h"
#include "esp_elf.h"
#include "private/elf_platform.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "run.h"
#include "arena.h"
#include "aot.h"
#include "tc_aot.h"
#include "t9.h"
#include "t9mem.h"

extern const tc_aot_api t9_aot_api;
enum { MAX_ALLOC = 4, CODE_ALIGN = 64 };
static esp_elf_t elf;
static int loaded;
static const tc_aot_prog *prog;
static jmp_buf trap_jb;
static volatile int trap_code;
static void *allocs[MAX_ALLOC];
static uint32_t mem_limit;
static uint8_t *code;
static int dead;

volatile int t9_aot_running;
int tc_host_aot_chip(void) { return TC_AOT_CHIP_ESP32S3; }

/* The image has the same code pool address on every launch. Other allocations use the engine heap. A snapshot holds both. */
void *esp_elf_malloc(uint32_t n, bool exec) {
    if (!exec) return t9_calloc(1, n);
    uint8_t *pool = tc_arena_pool(1), *at = (uint8_t *)(((uintptr_t)pool + CODE_ALIGN - 1) & ~(uintptr_t)(CODE_ALIGN - 1));
    if (code) { printf("aot: the code pool still holds another image\n"); return NULL; }
    if ((uint64_t)(at - pool) + n > tc_board_now()->pool) { printf("aot: the machine code needs %u KB, the code pool has %u KB\n", (unsigned)(n / 1024), (unsigned)(tc_board_now()->pool / 1024)); return NULL; }
    memset(at, 0, n);
    return code = at;
}
void esp_elf_free(void *p) { if (p && p == code) code = NULL; else t9_free(p); }
static void *h_alloc(size_t n) {
    int i = 0;
    while (i < MAX_ALLOC && allocs[i]) i++;
    if (i < MAX_ALLOC && (allocs[i] = t9_calloc(1, n ? n : 1))) return allocs[i];
    size_t used, left, largest;
    t9mem_stats(&used, &left, &largest);
    printf("aot: no %u KB for the program's memory: the engine heap has %u KB free, %u KB in one block\n", (unsigned)(n / 1024), (unsigned)(left / 1024), (unsigned)(largest / 1024));
    return NULL;
}
static void *h_grow(void *p, size_t old, size_t n) {
    int i = 0;
    while (i < MAX_ALLOC && allocs[i] != p) i++;
    if (i == MAX_ALLOC || n > mem_limit) return NULL;
    const uintptr_t was = (uintptr_t)p;
    uint8_t *q = t9_realloc(p, n);
    if (!q) return NULL;
    tc_gray_moved(was, old, q);
    memset(q + old, 0, n - old);
    return allocs[i] = q;
}
static void h_free(void *p) { for (int i = 0; i < MAX_ALLOC; i++) if (allocs[i] == p) { t9_free(p); allocs[i] = NULL; } }
void tc_host_wasm_memory_limit(uint32_t bytes) { mem_limit = bytes; }
static void h_trap(int code) { trap_code = code; longjmp(trap_jb, 1); }

static const char *trap_text(int code) {                         /* The codes follow the order of wasm_rt_trap_t in wasm2c. */
    switch (code) {
    case 1: return "memory access out of bounds"; case 2: return "integer overflow"; case 3: return "integer divide by zero"; case 4: return "invalid conversion to integer";
    case 5: return "unreachable executed"; case 6: return "invalid indirect call"; case 7: return "null reference"; case 10: return "call stack exhausted"; default: return "trapped";
    }
}

static int guarded(int (*f)(int), int arg, int *ret) {
    if (setjmp(trap_jb)) { dead = 1; tc_run_fail("wasm", prog->fuel && *prog->fuel < 0 ? "program used up its time budget in one call" : trap_text(trap_code)); return 0; }
    if (prog->fuel) *prog->fuel = TC_AOT_FUEL;
    *ret = f(arg);
    return 1;
}
static int call_call(int what) { return prog->call(what); }
static int call_file(int kind) { return prog->cart_file(kind); }
static int call_start(int len) { return prog->cart_start((uint32_t)len); }
static int call_buffer(int len) { return (int)prog->cart_buffer((uint32_t)len); }

void tc_host_wasm_unload(void) {
    if (!loaded) return;
    esp_elf_deinit(&elf);
    loaded = 0;
    prog = NULL;
    t9_aot_running = 0;
    for (int i = 0; i < MAX_ALLOC; i++) { t9_free(allocs[i]); allocs[i] = NULL; }
}

static size_t src_size(void *ctx) { (void)ctx; return tc_aot_staged()->elf_len; }
static int src_read(void *ctx, size_t off, void *buf, size_t len) { (void)ctx; return tc_aot_read((uint32_t)off, buf, (uint32_t)len) ? -EIO : 0; }
static void src_close(void *ctx) { t9_free(ctx); }

int tc_host_wasm_load(const uint8_t *bin, uint32_t len, int traits, uint32_t heap_bytes) {
    (void)bin; (void)len;
    tc_host_wasm_unload();
    const tc_cart_aot *a = tc_aot_staged();
    if (!a || a->chip != TC_AOT_CHIP_ESP32S3 || a->abi != TC_AOT_ABI) return 0;
    if (a->mem_bytes > heap_bytes) {
        printf("aot: the program's memory (%u KB) is over the board's budget of %u KB: wasm3 runs the program\n", (unsigned)(a->mem_bytes / 1024), (unsigned)(heap_bytes / 1024));
        return 0;
    }
    mem_limit = heap_bytes;
    uint8_t *work = t9_malloc_high(TC_AOT_WORK);
    if (!work) { printf("aot: no memory to read the machine code: wasm3 runs the program\n"); return 0; }
    const int64_t t0 = esp_timer_get_time();
    if (tc_aot_open(work)) {
        t9_free(work);
        printf("aot: the machine code is damaged or cannot be read (CRC-32, blocks): wasm3 runs the program\n");
        return 0;
    }
    dead = trap_code = 0;
    esp_elf_init(&elf);
    loaded = 1;
    static tc_aot_host host;
    void *box[2] = { NULL, NULL };
    host = (tc_aot_host){ .abi = TC_AOT_ABI, .api_count = TC_AOT_API_COUNT, .mem_alloc = h_alloc, .mem_grow = h_grow, .mem_free = h_free, .trap = h_trap, .api = t9_aot_api };
    box[0] = &host;
    const elf_source_t src = { .size = src_size, .read = src_read, .close = src_close, .ctx = work };      /* The loader calls close, which frees the work buffer, before it returns. */
    int rr = esp_elf_relocate_source(&elf, &src), rq = -1;
    if (!rr) {
        if (!setjmp(trap_jb)) rq = esp_elf_request(&elf, 0, 1, (char **)box);
        else elf.lifecycle_busy = false;                   /* A trap jumps out of the entry function. esp_elf_deinit frees nothing while the entry is marked as running, so clear the mark. */
    }
    if (rr || rq < 0 || !box[1]) {
        printf("aot: the machine code does not load (relocate %d, entry %d, trap %d): wasm3 runs the program\n", rr, rq, trap_code);
        tc_host_wasm_unload();
        return 0;
    }
    prog = box[1];
    t9_aot_running = 1;
    printf("aot: machine code of %u bytes loaded in %u us, program memory %u KB to start\n", (unsigned)a->elf_len, (unsigned)(esp_timer_get_time() - t0), (unsigned)(a->mem_bytes / 1024));
    return traits & TC_WASM_OPENS || prog->cart_buffer ? 2 : 1;
}

/* After a wake, the pool holds the snapshot image, but the instruction cache holds the code of this boot's launch. Flush the cache. */
void t9_aot_woken(void) { if (loaded && esp_elf_arch_flush(&elf)) { dead = 1; tc_run_fail("wasm", "the machine code could not be put back after the wake"); } }

int tc_host_wasm_call(int what) {
    int r;
    if (!prog || dead) return 0;
    guarded(call_call, what, &r);
    return 0;
}

int tc_host_wasm_data(const uint8_t *body, uint32_t len, int file_kind) {
    int r = 0, off;
    uint32_t size;
    if (!prog || dead) return TC_DATA_TRAP;
    if (file_kind >= 0) {
        if (!prog->cart_file) { tc_run_fail("wasm", "the program does not export cart_file(i32) -> i32: it opens no user's files"); return TC_DATA_NO_EXPORTS; }
        if (!guarded(call_file, file_kind, &r)) return TC_DATA_TRAP;
        if (r) { tc_run_fail("wasm", "the program does not take a file of this kind"); return TC_DATA_NO_EXPORTS; }
    }
    if ((body && !prog->cart_buffer) || !prog->cart_start) { tc_run_fail("wasm", body ? "the program does not export cart_buffer(i32) -> i32 and cart_start(i32) -> i32" : "the program does not export cart_start(i32) -> i32"); return TC_DATA_NO_EXPORTS; }
    if (body) {                                           /* body is NULL for a ranged cart. The program reads the data with data_read. */
        if (!guarded(call_buffer, (int)len, &off)) return TC_DATA_TRAP;
        if (!off) { tc_run_fail("wasm", "cart data is too big for this program"); return TC_DATA_TOO_BIG; }
        uint8_t *mem = prog->memory(&size);
        if ((uint32_t)off > size || len > size - (uint32_t)off) { tc_run_fail("wasm", "cart_buffer returned a block outside the program's memory"); return TC_DATA_BAD_OFFSET; }
        memcpy(mem + off, body, len);
    }
    if (!guarded(call_start, (int)len, &r)) return TC_DATA_TRAP;
    if (r) tc_run_fail("wasm", "the program refused the cart data");
    return r;
}

uint32_t tc_host_wasm_memory(void) { uint32_t n = 0; if (prog) prog->memory(&n); return n; }
