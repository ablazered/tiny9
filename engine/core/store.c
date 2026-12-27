#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "store.h"
#include "run.h"

/* A key "h/<id>/<version>" holds an old program version. Install and program lookup ignore these catalog entries. */
static tc_store_entry *catalog;
static int count, cap;

static int reserve(void) {
    if (count < cap) return 1;
    int n = cap ? cap * 2 : 64;
    tc_store_entry *p = realloc(catalog, (size_t)n * sizeof *p);
    if (!p) return 0;
    catalog = p; cap = n;
    return 1;
}
static tc_store_entry *new_row(void) {
    if (!reserve()) return NULL;
    tc_store_entry *e = &catalog[count++];
    memset(e, 0, sizeof *e);
    return e;
}
static char message[160];

const char *tc_store_message(void) { return message; }

static int is_data(const tc_cart_info *ci) { return ci->type == TC_CART_DATA; }
static int is_history_key(const char *key) { return key[0] == 'h' && key[1] == '/'; }

static int same_identity(const tc_store_entry *e, const tc_cart_info *ci) {
    if ((e->type == TC_CART_DATA) != is_data(ci)) return 0;
    return is_data(ci) ? !strcmp(e->target, ci->target) && !strcmp(e->name, ci->name) : !strcmp(e->id, ci->id);
}

static tc_store_entry *find(const tc_cart_info *ci) {
    for (int i = 0; i < count; i++) if (!is_history_key(catalog[i].key) && same_identity(&catalog[i], ci)) return &catalog[i];
    return NULL;
}

static void show(tc_store_entry *e, const char *key, int builtin, const tc_cart_info *ci, uint32_t file_len) {
    snprintf(e->key, sizeof e->key, "%s", key);
    snprintf(e->name, sizeof e->name, "%s", ci->name);
    snprintf(e->target, sizeof e->target, "%s", ci->target);
    snprintf(e->id, sizeof e->id, "%s", ci->id);
    snprintf(e->shelf, sizeof e->shelf, "%s", ci->shelf);
    e->type = ci->type; e->builtin = (uint8_t)builtin;
    e->version = ci->version; e->crc32 = ci->crc32; e->file_len = file_len;
    e->raw_len = ci->raw_len; e->load_len = ci->load_len; e->flags = ci->flags; e->hints = ci->hints; e->need = ci->need;
}

static void on_item(const char *key, int builtin, const uint8_t *header, uint32_t header_len, uint32_t file_len) {
    tc_cart_info ci;
    const int ro = builtin == TC_STORE_BUILTIN;           /* TC_STORE_BUILTIN is the read-only layer. A TC_STORE_WITH_IMAGE cart (shipped with the image) is a normal user cart. */
    if (strlen(key) > TC_STORE_KEY_MAX || tc_cart_parse_header(header, header_len, &ci) || ci.total_len > file_len) return;
    if (is_history_key(key)) {
        tc_store_entry *h = ro ? NULL : new_row();
        if (h) show(h, key, 0, &ci, file_len);
        return;
    }
    tc_store_entry *e = find(&ci);
    if (!e) {
        if (!(e = new_row())) return;
        show(e, key, builtin, &ci, file_len);
    } else if (ci.version > e->version || (ci.version == e->version && !ro)) {
        show(e, key, builtin, &ci, file_len);
    }
    if (ro) e->has_builtin = 1; else e->user_len = file_len;
}

int tc_store_scan(void) {
    count = 0;
    tc_host_store_list(on_item);
    return count;
}

void tc_store_release(void) { free(catalog); catalog = NULL; count = cap = 0; }

const tc_store_entry *tc_store_entry_at(int i) { return i >= 0 && i < count ? &catalog[i] : NULL; }

int32_t tc_store_read_loaded(const char *key, uint8_t *buf, uint32_t cap) {
    int32_t n = tc_host_store_read(key, buf, cap);
    if (n > 0) return n;
    tc_cart_info ci;
    if (cap < TC_CART_FIXED_LEN || tc_host_store_read_at(key, 0, buf, TC_CART_FIXED_LEN) != TC_CART_FIXED_LEN) return -1;
    const uint32_t hl = buf[10] | (uint32_t)buf[11] << 8;
    if (hl > cap || tc_host_store_read_at(key, 0, buf, hl) != (int32_t)hl || tc_cart_parse_header(buf, hl, &ci) || ci.load_len > cap) return -1;
    if (ci.load_len > hl && tc_host_store_read_at(key, hl, buf + hl, ci.load_len - hl) != (int32_t)(ci.load_len - hl)) return -1;
    return (int32_t)ci.load_len;
}

const uint8_t *tc_store_program(const char *id, uint32_t *len, const char **key) {
    tc_store_scan();
    for (int i = 0; i < count; i++) {
        if (is_history_key(catalog[i].key) || catalog[i].type == TC_CART_DATA || strcmp(catalog[i].id, id)) continue;
        uint8_t *scratch = tc_arena_scratch();
        int32_t n = tc_store_read_loaded(catalog[i].key, scratch, tc_board_now()->file_max);
        if (n <= 0) return NULL;
        *len = (uint32_t)n;
        if (key) *key = catalog[i].key;
        return scratch;
    }
    return NULL;
}

__attribute__((weak)) int32_t tc_host_store_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len) {
    uint8_t *whole = tc_arena_scratch();
    int32_t n = tc_host_store_read(key, whole, tc_board_now()->body_max);
    if (n < 0 || off > (uint32_t)n || len > (uint32_t)n - off) return -1;
    memmove(buf, whole + off, len);
    return (int32_t)len;
}

__attribute__((format(printf, 2, 3))) static int refuse(int code, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(message, sizeof message, fmt, ap);
    va_end(ap);
    return code;
}

static int parse_error(int e) {
    return refuse(e == TC_CART_TOO_NEW ? TC_INSTALL_TOO_NEW : TC_INSTALL_BAD_CART, "not an installable cartridge: %s", tc_cart_err_name(e));
}

static int version_rule(const tc_store_entry *old, const tc_cart_info *ci, int *result) {
    if (ci->version > old->version) return 0;
    if (ci->version == old->version && ci->crc32 == old->crc32) { *result = refuse(TC_INSTALL_SAME, "'%s' version %u is already installed", ci->name, (unsigned)ci->version); return 1; }
    if (ci->version == old->version) { *result = refuse(TC_INSTALL_CONFLICT, "version %u is installed with different content", (unsigned)ci->version); return 1; }
    *result = refuse(TC_INSTALL_OLDER, "version %u is installed, this cart is %u", (unsigned)old->version, (unsigned)ci->version);
    return 1;
}

uint32_t tc_store_room(void) {
    uint32_t used = 0, cap = tc_board_now()->store, host = tc_host_store_free();
    for (int i = 0; i < count; i++) used += is_history_key(catalog[i].key) ? catalog[i].file_len : catalog[i].user_len;
    uint32_t room = used >= cap ? 0 : cap - used;
    return room < host ? room : host;
}

/* Unpacking a blob (expand.c) puts the stored bytes at the end of the body window and the raw bytes at the start. Both must fit together. */
static int check_packs(const tc_cart_info *ci) {
    uint32_t n, table, cap = tc_board_now()->body_max;
    int e = tc_cart_packs_in(ci->body, ci->body_len < TC_PACK_TABLE_MAX ? ci->body_len : TC_PACK_TABLE_MAX, ci->body_len, &n, &table);
    for (uint32_t i = 0, pos = 0; !e && i < n; i++) {
        tc_pack p;
        if ((e = tc_cart_pack_next(ci->body, table, &pos, &p))) break;
        if ((uint64_t)p.raw_len + p.stored_len > cap) return refuse(TC_INSTALL_TOO_BIG, "blob '%.*s' is %u bytes (%u stored): together they must fit the %u bytes of the data window", p.name_len, (const char *)p.name, (unsigned)p.raw_len, (unsigned)p.stored_len, (unsigned)cap);
        e = tc_cart_pack_read(ci->body, ci->body_len, &p, tc_arena_scratch(), cap);
    }
    return e ? parse_error(e) : 0;
}

static int store_cart(const tc_cart_info *ci, const uint8_t *buf, tc_cart_read_fn rd, void *ctx) {
    int result;
    tc_store_scan();
    const tc_store_entry *old = find(ci);
    if (old && version_rule(old, ci, &result)) return result;
    if (!old && !reserve()) return refuse(TC_INSTALL_NO_SPACE, "no memory for one more catalog row (%u bytes)", (unsigned)sizeof(tc_store_entry));
    uint32_t reusable = old ? old->user_len : 0, free_bytes = tc_store_room();
    if (ci->total_len > free_bytes + reusable) return refuse(TC_INSTALL_NO_SPACE, "needs %u bytes, %u free", (unsigned)ci->total_len, (unsigned)(free_bytes + reusable));
    char key[TC_STORE_KEY_MAX + 1];
    if (is_data(ci)) snprintf(key, sizeof key, "d/%s/%s", ci->target, ci->name); else snprintf(key, sizeof key, "p/%s", ci->id);
    if (buf ? tc_host_store_put(key, buf, ci->total_len) : tc_host_store_put_from(key, ci->total_len, rd, ctx)) return refuse(TC_INSTALL_PUT_FAILED, "the host could not store '%s'", ci->name);
    return refuse(old ? TC_INSTALL_REPLACED : TC_INSTALL_NEW, old ? "'%s' updated to version %u" : "'%s' installed, version %u", ci->name, (unsigned)ci->version);
}

__attribute__((weak)) int tc_host_store_put_from(const char *key, uint32_t len, tc_cart_read_fn rd, void *ctx) { (void)key; (void)len; (void)rd; (void)ctx; return -1; }

static int install_ranged(const tc_cart_info *ci, const uint8_t *buf, tc_cart_read_fn rd, void *ctx) {
    uint32_t chunk = tc_board_now()->body_max < 65536u ? tc_board_now()->body_max : 65536u, window = 0;
    int e = tc_cart_crc_stream(ci, rd, ctx, tc_arena_scratch(), chunk);
    if (!e && (ci->flags & TC_CART_FLAG_DEFLATE)) e = tc_cart_blocks_check(ci->header_len, ci->body_len, ci->raw_len, rd, ctx, tc_arena_scratch(), chunk, &window);
    if (e) return parse_error(e);
    if (window > tc_board_now()->body_max) return refuse(TC_INSTALL_TOO_BIG, "a block needs %u bytes of the data window (raw and stored together), the board has %u", (unsigned)window, (unsigned)tc_board_now()->body_max);
    return store_cart(ci, buf, rd, ctx);
}

static int32_t memory_read(void *ctx, uint32_t off, uint8_t *dst, uint32_t n) { memcpy(dst, (const uint8_t *)ctx + off, n); return (int32_t)n; }

static int header_ok(const tc_cart_info *ci) {
    uint32_t cover_len = ci->cover.bits ? 7 + (uint32_t)(ci->cover.w + 7) / 8 * ci->cover.h : 0;
    if (ci->header_len - cover_len > TC_STORE_HDR_MAX) return refuse(TC_INSTALL_BAD_CART, "header is %u bytes without the cover, at most %u", ci->header_len - cover_len, TC_STORE_HDR_MAX);
    return 0;
}

int tc_cart_install_ranged(const uint8_t *header, uint32_t header_len, uint32_t file_len, tc_cart_read_fn rd, void *ctx) {
    tc_cart_info ci;
    int e = tc_cart_parse_header(header, header_len, &ci);
    if (e) return parse_error(e);
    if (!(ci.flags & TC_CART_FLAG_RANGED) || ci.total_len != file_len) return refuse(TC_INSTALL_BAD_CART, "not a ranged cartridge of %u bytes", (unsigned)file_len);
    if ((e = header_ok(&ci))) return e;
    return install_ranged(&ci, NULL, rd, ctx);
}

int tc_cart_install(const uint8_t *buf, uint32_t len) {
    tc_cart_info ci;
    int e = tc_cart_parse(buf, len, &ci);
    if (e) return parse_error(e);
    if ((e = header_ok(&ci))) return e;
    if (ci.flags & TC_CART_FLAG_RANGED) return install_ranged(&ci, buf, memory_read, (void *)buf);
    const tc_board *board = tc_board_now();
    int body_is_data = (ci.flags & TC_CART_FLAG_BLOBS) || ci.type == TC_CART_DATA;
    uint32_t raw_max = body_is_data ? board->body_max : board->pool;
    if (ci.load_len > board->file_max || ci.raw_len > raw_max || (!body_is_data && ci.load_len > board->pool))
        return refuse(TC_INSTALL_TOO_BIG, "cartridge is larger than %u bytes", (unsigned)raw_max);
    if (ci.aot.part_len && !ci.part) return parse_error(TC_CART_TRUNCATED);
    if ((e = tc_cart_aot_check(&ci, memory_read, (void *)buf, tc_arena_scratch(), tc_board_now()->body_max < 65536u ? tc_board_now()->body_max : 65536u))) return parse_error(e);
    if ((e = tc_cart_body(&ci, tc_arena_scratch(), tc_board_now()->body_max))) return parse_error(e);
    if ((ci.flags & TC_CART_FLAG_BLOBS) && (e = tc_cart_blobs(tc_arena_scratch(), ci.raw_len, &(tc_blob_table){0}))) return parse_error(e);
    if ((ci.flags & TC_CART_FLAG_PACKS) && (e = check_packs(&ci))) return e;
    if (ci.type != TC_CART_DATA && !strcmp(ci.id, "launcher")) return refuse(TC_INSTALL_RESERVED, "id 'launcher' is reserved");
    return store_cart(&ci, buf, NULL, NULL);
}

int tc_store_delete(const char *key) {
    tc_store_scan();
    const tc_store_entry *e = NULL;
    for (int i = 0; i < count && !e; i++) if (!strcmp(catalog[i].key, key)) e = &catalog[i];
    if (!e) return refuse(TC_DELETE_NOT_FOUND, "no cartridge '%s'", key);
    if (e->builtin == TC_STORE_BUILTIN) return refuse(TC_DELETE_BUILTIN, "'%s' is built in", e->name);
    int orphans = 0;
    if (e->type != TC_CART_DATA && !e->has_builtin && !is_history_key(e->key))
        for (int i = 0; i < count; i++) orphans += catalog[i].type == TC_CART_DATA && !strcmp(catalog[i].target, e->id);
    char name[TC_CART_NAME_MAX + 1];
    snprintf(name, sizeof name, "%s", e->name);
    if (tc_host_store_delete(key)) return refuse(TC_DELETE_FAILED, "the host could not delete '%s'", name);
    refuse(0, "'%s' deleted", name);
    return orphans;
}

void tc_store_data_key(const char *target, const char *name, char *out) {
    if (snprintf(out, TC_SAVE_ID_MAX + 1, "%s/%s", target, name) <= TC_SAVE_ID_MAX) return;
    int keep = TC_SAVE_ID_MAX - 9;
    while (keep > 0 && ((uint8_t)out[keep] & 0xC0) == 0x80) keep--;
    snprintf(out + keep, (size_t)(TC_SAVE_ID_MAX + 1 - keep), "~%08x", (unsigned)tc_crc32_update(0, (const uint8_t *)name, (uint32_t)strlen(name)));
}
