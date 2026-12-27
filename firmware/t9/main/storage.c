#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "store.h"
#include "t9.h"
#include "storage.h"
#include "user_store.h"

static const char *TAG = "storage";

#define T9_HIB_KEY "hib"
typedef struct { t9_storage_item *items; int n; t9_storage_totals *t; } scan;

static void add(scan *s, const char *key, const char *name, const char *program, const char *saves, int kind, int deletable, uint32_t bytes) {
    if (s->n >= T9_ST_ITEMS_MAX) return;
    t9_storage_item *it = &s->items[s->n++];
    memset(it, 0, sizeof *it);
    snprintf(it->key, sizeof it->key, "%s", key);
    snprintf(it->name, sizeof it->name, "%s", name);
    snprintf(it->program, sizeof it->program, "%s", program);
    snprintf(it->saves, sizeof it->saves, "%s", saves);
    it->kind = (uint8_t)kind; it->deletable = (uint8_t)deletable; it->bytes = bytes;
}

static void on_builtin(void *ctx, const char *key, uint32_t bytes) {
    scan *s = ctx;
    s->t->carts_used += bytes;
    add(s, key, key, key, "", T9_ST_BUILTIN, 0, bytes);
}
static void on_file(void *ctx, const char *key, uint32_t size, int kind, const char *program, const char *save_key) {
    scan *s = ctx;
    add(s, key, key + 2, program, save_key, kind == T9_USER_CART ? T9_ST_CART : kind == T9_USER_DATA ? T9_ST_DATA : T9_ST_FILE, 1, size);
}
static void on_save(void *ctx, const char *key, uint32_t bytes) {
    scan *s = ctx;
    s->t->saves_used += bytes;
    add(s, key, key + (key[0] == 'p' && key[1] == '/' ? 2 : 0), "", "", T9_ST_SAVES, 1, bytes);
}

static int by_size(const void *a, const void *b) {
    const uint32_t x = ((const t9_storage_item *)a)->bytes, y = ((const t9_storage_item *)b)->bytes;
    return x < y ? 1 : x > y ? -1 : 0;
}

int t9_storage_scan(t9_storage_item *items, t9_storage_totals *totals) {
    scan s = { items, 0, totals };
    memset(totals, 0, sizeof *totals);
    uint32_t part = 0;
    t9_carts_entries(on_builtin, &s, &part);
    totals->carts_total = part;
    t9_user_each(on_file, &s);
    t9_user_info(&totals->user_total, &totals->user_free);
    t9_saves_each(on_save, &s);
    const esp_partition_t *sv = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "saves");
    totals->saves_total = sv ? sv->size : 0;
    for (int i = 0; i < s.n; i++) {
        if (items[i].kind != T9_ST_SAVES) continue;
        for (int j = 0; j < s.n; j++) if (items[j].saves[0] && !strcmp(items[j].saves, items[i].key)) { snprintf(items[i].program, sizeof items[i].program, "%s", items[j].name); break; }
    }
#ifdef T9_FIXED_MEM
    const uint32_t snap = t9_hibernate_snapshot_bytes();
    if (snap) add(&s, T9_HIB_KEY, "hibernation", "", "", T9_ST_SNAPSHOT, 1, snap);
#endif
    qsort(items, (size_t)s.n, sizeof *items, by_size);
    return s.n;
}

int t9_storage_delete(const char *key, int with_saves) {
    if (!strncmp(key, "u/", 2) || !strncmp(key, "s/", 2)) {
        char save[64] = "";
        if (with_saves) {
            t9_storage_item *items = malloc(sizeof(t9_storage_item) * T9_ST_ITEMS_MAX);
            t9_storage_totals t;
            if (!items) { ESP_LOGE(TAG, "no memory to find the saves of %s: nothing deleted", key); return -1; }
            int n = t9_storage_scan(items, &t);
            for (int i = 0; i < n; i++) if (!strcmp(items[i].key, key)) snprintf(save, sizeof save, "%s", items[i].saves);
            free(items);
        }
        if (t9_user_delete(key)) return -1;
        if (save[0]) t9_saves_delete(save);
        return 0;
    }
    if (!strncmp(key, "p/", 2)) return t9_saves_delete(key);
#ifdef T9_FIXED_MEM
    if (!strcmp(key, T9_HIB_KEY)) return t9_hibernate_discard();
#endif
    return -1;                                                         /* A cart that is part of the firmware image cannot be deleted. */
}

static int volume_key(const char *key) { return (key[0] == 'u' || key[0] == 's') && key[1] == '/'; }
static int saves_or_snapshot(const char *key) { return (key[0] == 'p' && key[1] == '/') || !strcmp(key, T9_HIB_KEY); }
int t9_storage_size(const char *key, uint32_t *size) {
    if (volume_key(key)) return t9_user_file_size(key, size);
    return saves_or_snapshot(key) ? -1 : t9_carts_size(key, size);
}
int32_t t9_storage_read(const char *key, uint32_t off, void *buf, uint32_t n) {
    if (volume_key(key)) return t9_user_file_read(key, off, buf, n);
    return saves_or_snapshot(key) ? -1 : tc_host_store_read_at(key, off, buf, n);
}

static t9_storage_item *cache;
static t9_storage_totals cache_totals;
static int cache_n;

int tc_host_storage_scan(void) {
    if (!cache) cache = heap_caps_malloc(sizeof *cache * T9_ST_ITEMS_MAX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!cache) cache = malloc(sizeof *cache * T9_ST_ITEMS_MAX);
    if (!cache) ESP_LOGE(TAG, "no memory for the storage list: it is shown empty");
    cache_n = cache ? t9_storage_scan(cache, &cache_totals) : 0;
    return cache_n;
}
int tc_host_storage_volumes(void) { return cache ? 3 : 0; }
void tc_host_storage_volume(int v, tc_storage_volume *out) {
    const t9_storage_totals *t = &cache_totals;
    *out = (tc_storage_volume){ "", 0, 0 };
    if (v == 0) *out = (tc_storage_volume){ "user files", (uint32_t)t->user_total, (uint32_t)(t->user_total - t->user_free) };
    else if (v == 1) *out = (tc_storage_volume){ "carts of the device", (uint32_t)t->carts_total, (uint32_t)t->carts_used };
    else if (v == 2) *out = (tc_storage_volume){ "saves", (uint32_t)t->saves_total, (uint32_t)t->saves_used };
}
void tc_host_storage_item(int i, tc_storage_item *out) {
    static const uint8_t KIND[T9_ST_KINDS] = { TC_ST_BUILTIN, TC_ST_CART, TC_ST_DATA, TC_ST_FILE, TC_ST_SAVES, TC_ST_SNAPSHOT };
    *out = (tc_storage_item){ "", "", "", "", 0, TC_ST_FILE, 0 };
    if (i < 0 || i >= cache_n) return;
    const t9_storage_item *it = &cache[i];
    *out = (tc_storage_item){ it->key, it->name, it->program, it->saves, it->bytes, KIND[it->kind], it->deletable };
}
int tc_host_storage_delete(const char *key, int with_saves) { return t9_storage_delete(key, with_saves); }
