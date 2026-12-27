#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#define DUP _dup
#else
#include <unistd.h>
#define DUP dup
#endif
#include "tinyk.h"
#include "run.h"
#include "tc.h"
#include "store.h"

static uint8_t g_img[TC_SAVE_SIZE];
void sim_fresh_saves(void) { memset(g_img, 0, sizeof g_img); }
void tc_host_save_load(uint8_t *buf, int len) { memcpy(buf, g_img, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { memcpy(g_img, buf, (size_t)len); }
void tc_host_exit_to_shell(void) {}
int tc_host_wasm_fast(int native) { (void)native; return tc_chip_estimated(); }      /* Same value as has("fast") on the board: 1 when the board runs the program as machine code. */

static FILE *real_out;
FILE *sim_stdout(void) { return real_out ? real_out : stdout; }
void sim_capture_log(const char *path) {
    fflush(stdout);
    real_out = fdopen(DUP(1), "w");
    if (!freopen(path, "w", stdout)) { fclose(real_out); real_out = NULL; }
}

static struct { char key[TC_STORE_KEY_MAX + 1]; const uint8_t *data; size_t n; } *rows;
static int nrows, rows_cap;
void sim_store_put(const char *key, const uint8_t *cart, size_t len) {
    if (nrows == rows_cap) {
        rows_cap = rows_cap ? rows_cap * 2 : 16;
        rows = realloc(rows, (size_t)rows_cap * sizeof *rows);
        if (!rows) abort();
    }
    snprintf(rows[nrows].key, sizeof rows[nrows].key, "%s", key);
    rows[nrows].data = cart; rows[nrows].n = len; nrows++;
}
void tc_host_store_list(tc_store_item_fn item) {
    for (int i = 0; i < nrows; i++) {
        tc_cart_info ci;
        if (rows[i].n < 12) continue;
        uint32_t hl = (uint32_t)(rows[i].data[10] | rows[i].data[11] << 8);
        if (hl > TC_STORE_LIST_HDR_MAX || tc_cart_parse_header(rows[i].data, (uint32_t)rows[i].n, &ci)) continue;
        item(rows[i].key, 1, rows[i].data, hl, (uint32_t)rows[i].n);
    }
}
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) {
    for (int i = 0; i < nrows; i++) if (!strcmp(rows[i].key, key)) { if (rows[i].n > cap) return -1; memcpy(buf, rows[i].data, rows[i].n); return (int32_t)rows[i].n; }
    return -1;
}
int32_t tc_host_store_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len) {
    if (!strcmp(key, TC_STORE_INSTRUMENTS)) {
        size_t n;
        const uint8_t *d = builtin_instruments(&n);
        if (off > n || len > n - off) return -1;
        memcpy(buf, d + off, len);
        return (int32_t)len;
    }
    for (int i = 0; i < nrows; i++) if (!strcmp(rows[i].key, key)) { if (off > rows[i].n || len > rows[i].n - off) return -1; memmove(buf, rows[i].data + off, len); return (int32_t)len; }
    return -1;
}
int tc_host_store_put(const char *key, const uint8_t *buf, uint32_t len) { (void)key; (void)buf; (void)len; return -1; }
int tc_host_store_delete(const char *key) { (void)key; return -1; }
uint32_t tc_host_store_free(void) { return 0; }
