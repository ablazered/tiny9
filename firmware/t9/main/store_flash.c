/* Cart store: the read-only "carts" partition, followed by the user volume. The partition is not memory-mapped (flash_esp.c). */
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "store.h"
#include "cartdir.h"
#include "t9.h"
#include "user_store.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static t9_cartdir *dir;
static SemaphoreHandle_t list_lock;               /* The engine task and the transfer screen server both list the store, so only one listing runs at a time. */

/* Allocated for one listing only, because on a board without PSRAM the buffer uses internal heap. */
static uint8_t *hdr_take(void) {
    uint8_t *h = heap_caps_malloc(TC_STORE_LIST_HDR_MAX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!h) h = malloc(TC_STORE_LIST_HDR_MAX);
    if (!h) ESP_LOGE("carts", "no memory for the header of a listing (%u B): the cartridges are not listed", (unsigned)TC_STORE_LIST_HDR_MAX);
    return h;
}
static void each_cart(t9_cartdir_fn fn, void *ctx) {
    xSemaphoreTake(list_lock, portMAX_DELAY);
    uint8_t *h = hdr_take();
    if (h) t9_cartdir_each(dir, h, TC_STORE_LIST_HDR_MAX, fn, ctx);
    free(h);
    xSemaphoreGive(list_lock);
}

int t9_carts_init(void) {
    const t9_flash *fl = t9_flash_partition("carts");
    dir = heap_caps_malloc(sizeof *dir, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!dir) dir = malloc(sizeof *dir);
    list_lock = xSemaphoreCreateMutex();
    if (!fl || !dir || !list_lock) return -1;
    if (t9_cartdir_open(dir, fl)) { ESP_LOGW("carts", "the carts partition holds no valid cartridge directory (run carts.py)"); return -1; }
    ESP_LOGI("carts", "%u cartridges", (unsigned)dir->count);
    return 0;
}

/* CRC of the cartridge directory. A snapshot is restored only over the same carts. */
uint32_t t9_carts_id(void) { uint32_t c = 0; if (dir) memcpy(&c, dir->raw + 12, 4); return c; }

int t9_carts_size(const char *key, uint32_t *len) { uint32_t off; return t9_cartdir_find(dir, key, &off, len); }

uint8_t *t9_cart_load(const char *key, uint32_t *len) {
    uint32_t off, n;
    if (t9_cartdir_find(dir, key, &off, &n)) return NULL;
    uint8_t *f = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!f) f = malloc(n);
    if (f && dir->fl.read(dir->fl.ctx, off, f, n)) { free(f); return NULL; }
    if (f && len) *len = n;
    return f;
}

static int hidden(const char *key) { return !strcmp(key, "launcher") || !strcmp(key, TC_STORE_INSTRUMENTS); }

static tc_store_item_fn list_item;
static void list_one(void *ctx, const char *key, const uint8_t *header, uint32_t len, uint32_t header_len) {
    (void)ctx;
    if (!hidden(key)) list_item(key, 1, header, header_len, len);
}
typedef struct { void (*fn)(void *, const char *, uint32_t); void *ctx; } entry_ctx;
static void entry_one(void *ctx, const char *key, const uint8_t *header, uint32_t len, uint32_t header_len) {
    (void)header; (void)header_len;
    const entry_ctx *ec = ctx;
    if (!hidden(key)) ec->fn(ec->ctx, key, len);
}
void t9_carts_entries(void (*fn)(void *ctx, const char *key, uint32_t bytes), void *ctx, uint32_t *partition_bytes) {
    entry_ctx ec = { fn, ctx };
    each_cart(entry_one, &ec);
    if (partition_bytes) *partition_bytes = dir->fl.size;
}
typedef struct { void (*fn)(void *, const tc_cart_info *); void *ctx; } program_ctx;
static void program_one(void *ctx, const char *key, const uint8_t *header, uint32_t len, uint32_t header_len) {
    (void)key; (void)len;
    const program_ctx *pc = ctx;
    tc_cart_info ci;
    if (!tc_cart_parse_header(header, header_len, &ci)) pc->fn(pc->ctx, &ci);
}
void t9_carts_programs(void (*fn)(void *, const tc_cart_info *), void *ctx) {
    program_ctx pc = { fn, ctx };
    each_cart(program_one, &pc);
}
#ifdef T9_DEBUG_SHELL
#include "esp_timer.h"
volatile int64_t t9_dbg_list_us;
volatile uint32_t t9_dbg_list_calls;
void tc_host_store_list(tc_store_item_fn item) {
    const int64_t t0 = esp_timer_get_time();
    list_item = item;
    each_cart(list_one, NULL);
    t9_user_list(item);
    t9_dbg_list_us += esp_timer_get_time() - t0;
    t9_dbg_list_calls++;
}
#else
void tc_host_store_list(tc_store_item_fn item) {
    list_item = item;
    each_cart(list_one, NULL);
    t9_user_list(item);
}
#endif

int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) {
    if ((key[0] == 'u' || key[0] == 's') && key[1] == '/') return t9_user_read(key, buf, cap);
    uint32_t off, n;
    if (t9_cartdir_find(dir, key, &off, &n) || n > cap || dir->fl.read(dir->fl.ctx, off, buf, n)) return -1;
    return (int32_t)n;
}

int32_t tc_host_store_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len) {
    uint32_t base, n;
    if ((key[0] == 'u' || key[0] == 's') && key[1] == '/') return t9_user_read_at(key, off, buf, len);
    if (t9_cartdir_find(dir, key, &base, &n) || off > n || len > n - off || dir->fl.read(dir->fl.ctx, base + off, buf, len)) return -1;
    return (int32_t)len;
}

int tc_host_store_put(const char *key, const uint8_t *buf, uint32_t len) { (void)key; (void)buf; (void)len; return -1; }
int tc_host_store_delete(const char *key) { return t9_user_delete(key); }
uint32_t tc_host_store_free(void) { uint64_t total, free_bytes; return t9_user_info(&total, &free_bytes) ? 0 : free_bytes > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)free_bytes; }
