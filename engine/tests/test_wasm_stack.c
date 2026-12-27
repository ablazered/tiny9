/* Checks that a WASM program fits a small native stack under wasm3 built without tail calls, as on Xtensa. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "tc.h"
#include "run.h"

extern uintptr_t m3_stack_floor;
extern uint32_t m3_ops;

static const uint8_t *data_cart; static uint32_t data_len;
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }
int tc_data_read(const char *name, int off, uint8_t *dst, int len) {
    if (name[0] || !data_cart || off < 0) return -1;
    if ((uint32_t)off >= data_len || len <= 0) return 0;
    uint32_t k = data_len - (uint32_t)off < (uint32_t)len ? data_len - (uint32_t)off : (uint32_t)len;
    memcpy(dst, data_cart + off, k);
    return (int)k;
}

static uint8_t *slurp(const char *path, uint32_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "test_wasm_stack: cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)len + 1);
    if (fread(b, 1, (size_t)len, f) != (size_t)len) exit(2);
    fclose(f);
    *n = (uint32_t)len;
    return b;
}

enum { STACK = 1 << 20, PAINT = 0xA5, FRAMES = 3 };
static unsigned char *stk;
static const char *module;
static const uint8_t *bin; static uint32_t bin_len;
static long limit, room = -1;
static int result;

static long used(void) { long i = 0; while (i < STACK && stk[i] == PAINT) i++; return STACK - i; }

static void *run(void *arg) {
    (void)arg;
    long start = used();
    if (room >= 0) m3_stack_floor = (uintptr_t)stk + (uintptr_t)(STACK - start - room);
    int rc = tc_run_wasm(bin, bin_len);
    if (!rc && data_cart) rc = tc_run_wasm_data(data_cart, data_len);
    for (int k = 0; k < FRAMES && !rc; k++) {
        tc_set_buttons(0);
        tc_advance((uint32_t)k * 34);
    }
    const char *err = tc_run_error();
    long took = used() - start;
    printf("%s: %ld bytes, %u operations\n", module, took, m3_ops);
    if (room < 0) {
        if (err) { printf("FAIL: %s\n", err); result = 1; }
        else if (took > limit) { printf("FAIL: over the limit of %ld bytes\n", limit); result = 1; }
    } else if (!err || !strstr(err, "engine stack is used up")) { printf("FAIL: with the floor %ld bytes below the start the program did not stop with the stack error (error: %s)\n", room, err ? err : "none"); result = 1; }
    return NULL;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: test_wasm_stack MODULE LIMIT [DATA|- [ROOM]]\n"); return 2; }
    module = argv[1];
    limit = atol(argv[2]);
    bin = slurp(module, &bin_len);                  /* The files are read outside the thread, because the first calls to stdio and malloc use stack that would count in the measurement. */
    if (argc > 3 && strcmp(argv[3], "-")) data_cart = slurp(argv[3], &data_len);
    if (argc > 4) room = atol(argv[4]);
    unsigned char *m = mmap(NULL, STACK, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (m == MAP_FAILED) return 2;
    stk = m;
    memset(stk, PAINT, STACK);
    pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setstack(&at, stk, STACK);
    pthread_t t;
    pthread_create(&t, &at, run, NULL);
    pthread_join(t, NULL);
    return result;
}
