/* Fuzzer for cartridge files. Input: a flags byte (1 fix header CRC, 2 code part CRC, 4 raw_len, 8 pack CRC, 16 small windows), then the file. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arena.h"
#include "aot.h"
#include "cart.h"
#include "cover.h"
#include "expand.h"
#include "run.h"
#include "sheet.h"
#include "store.h"
#include "tc.h"
#include "fuzz.h"

const tc_board *tc_board_cur = TC_BOARD_FIRST;
tc_arena *tc_mem_p;
const tc_blocks *tc_arena_blocks(void) {
    static tc_blocks of[2];
    tc_blocks *const p = &of[tc_board_cur != TC_BOARD_FIRST];
    if (!p->pool) {
        const tc_board *d = tc_board_cur;
        p->pool = fuzz_alloc(d->pool, 16); p->file = fuzz_alloc(d->file_max, 16); p->scratch = fuzz_alloc(d->body_max, 16); p->data = fuzz_alloc(d->body_max, 16);
        p->gen = 1 + (tc_board_cur != TC_BOARD_FIRST);
    }
    return p;
}
static char program[TC_CART_ID_MAX + 1];
const char *tc_program_id(void) { return program; }
uint32_t tc_algo_work;
static tc_sheet sheet;
int tc_sheet_create(int i, int w, int h, int tw, int th) {
    (void)i; (void)tw; (void)th;
    FUZZ_CHECK(w > 0 && h > 0 && w <= TC_COVER_W_MAX && h <= TC_COVER_H_MAX);
    if (sheet.bits) { fuzz_free(sheet.bits); fuzz_free(sheet.mask); }
    sheet = (tc_sheet){ .w = w, .h = h, .stride = (w + 7) / 8 };
    sheet.bits = fuzz_alloc((size_t)sheet.stride * (size_t)h, 1); sheet.mask = fuzz_alloc((size_t)sheet.stride * (size_t)h, 1);
    return SHEET_OK;
}
const tc_sheet *tc_sheet_current(void) { return &sheet; }

static uint8_t *stored;
static uint32_t stored_len;
static char stored_key[TC_STORE_KEY_MAX + 1];
void tc_host_store_list(tc_store_item_fn item) {
    if (!stored) return;
    uint32_t h = stored[10] | (uint32_t)stored[11] << 8;
    if (h > stored_len) h = stored_len;
    if (h > TC_STORE_LIST_HDR_MAX) h = TC_STORE_LIST_HDR_MAX;
    uint8_t *header = fuzz_copy(stored, h);
    item(stored_key, TC_STORE_USER, header, h, stored_len);
    fuzz_free(header);
}
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) {
    if (!stored || strcmp(key, stored_key) || stored_len > cap) return -1;
    memcpy(buf, stored, stored_len);
    return (int32_t)stored_len;
}
int32_t tc_host_store_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len) {
    if (!stored || strcmp(key, stored_key) || off > stored_len || len > stored_len - off) return -1;
    memcpy(buf, stored + off, len);
    return (int32_t)len;
}
static void drop(void) { if (stored) fuzz_free(stored); stored = NULL; stored_len = 0; }
int tc_host_store_put(const char *key, const uint8_t *buf, uint32_t len) {
    drop();
    snprintf(stored_key, sizeof stored_key, "%s", key);
    FUZZ_CHECK(!strcmp(stored_key, key));
    stored = fuzz_copy(buf, len);
    stored_len = len;
    return 0;
}
int tc_host_store_put_from(const char *key, uint32_t len, tc_cart_read_fn rd, void *ctx) {
    uint8_t *all = fuzz_alloc(len, 1);
    int r = rd(ctx, 0, all, len) == (int32_t)len ? tc_host_store_put(key, all, len) : -1;
    fuzz_free(all);
    return r;
}
int tc_host_store_delete(const char *key) { if (!stored || strcmp(key, stored_key)) return -1; drop(); return 0; }
uint32_t tc_host_store_free(void) { return 16u << 20; }

typedef struct { const uint8_t *p; uint32_t n; } file;
static int32_t file_read(void *ctx, uint32_t off, uint8_t *dst, uint32_t n) {
    const file *f = ctx;
    if (off > f->n || n > f->n - off) return -1;
    memcpy(dst, f->p + off, n);
    return (int32_t)n;
}

static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> 8 * i); }

static void repair(uint8_t *f, uint32_t n, int flags) {
    static uint8_t raw[2 << 20];
    tc_cart_info ci;
    if (tc_cart_parse_header(f, n, &ci)) return;
    const int packs = (ci.flags & TC_CART_FLAG_PACKS) != 0, stream = (ci.flags & TC_CART_FLAG_DEFLATE) && !(ci.flags & TC_CART_FLAG_RANGED);
    uint32_t count;
    tc_inflate_res r;
    if ((flags & 8) && packs && ci.body && !tc_cart_packs(ci.body, ci.body_len, &count))
        for (uint32_t i = 0, pos = 0; i < count; i++) {
            tc_pack p;
            tc_cart_pack_next(ci.body, ci.body_len, &pos, &p);
            uint8_t *at = f + ((p.name + p.name_len) - f) + 9;
            const uint8_t *s = ci.body + p.off;
            if (p.method == 0) put32(at + 4, tc_crc32_update(0, s, p.stored_len));
            else if (!tc_inflate(s, p.stored_len, raw, sizeof raw, &r)) { put32(at, r.out_len); put32(at + 4, tc_crc32_update(0, raw, r.out_len)); }
        }
    if ((flags & 2) && ci.part)                                                            /* The CRC-32 of the code part is the last field of the part record. Set this field before computing the header CRC-32. */
        for (uint32_t at = TC_CART_FIXED_LEN; at + 3 + TC_CART_AOT_TLV_LEN <= ci.header_len; at++)
            if (f[at] == TC_CART_TLV_AOT && f[at + 1] == TC_CART_AOT_TLV_LEN && !f[at + 2]) { put32(f + at + 3 + 15, tc_crc32_update(0, ci.part, ci.aot.part_len)); break; }
    if ((flags & 4) && stream && ci.body) {
        int dict = (ci.flags & TC_CART_FLAG_DICT1) != 0;
        if (!tc_inflate_dict(ci.body, ci.body_len, raw, sizeof raw, dict ? tc_dict_v1 : 0, dict ? tc_dict_v1_len : 0, &r)) put32(f + 16, r.out_len);
    }
    if ((flags & 1) && ci.body && !tc_cart_parse_header(f, n, &ci)) {
        const uint8_t *b = ci.body;
        uint32_t len = ci.body_len;
        if (stream) {
            int dict = (ci.flags & TC_CART_FLAG_DICT1) != 0;
            if (ci.raw_len > sizeof raw || tc_inflate_dict(ci.body, ci.body_len, raw, ci.raw_len, dict ? tc_dict_v1 : 0, dict ? tc_dict_v1_len : 0, &r)) return;
            b = raw; len = r.out_len;
        }
        put32(f + 20, 0);
        put32(f + 20, tc_crc32_update(tc_crc32_update(0, f, ci.header_len), b, len));
    }
}

static uint8_t names[16][TC_BLOB_NAME_MAX];
static uint32_t name_len[16], nnames;
static void on_name(void *ctx, const uint8_t *s, uint32_t n) {
    (void)ctx;
    FUZZ_CHECK(n >= 1 && n <= TC_BLOB_NAME_MAX);
    if (nnames < 16) { memcpy(names[nnames], s, n); name_len[nnames++] = n; }
}

static void machine_code(const tc_cart_info *ci, const char *key) {
    static uint8_t *work;
    uint8_t dst[100];
    if (!work) work = fuzz_alloc(TC_AOT_WORK, 16);
    tc_aot_stage(ci, key);
    if (tc_aot_staged() && !tc_aot_open(work))
        for (uint32_t i = 0; i < 64; i++) if (tc_aot_read((uint32_t)((uint64_t)ci->aot.elf_len * i / 63), dst, i % 2 ? 1 : sizeof dst) && i % 2 && i < 63) break;
    tc_aot_stage(NULL, NULL);
}

static void parts(const uint8_t *f, uint32_t n) {
    tc_cart_info ci;
    int e = tc_cart_parse_header(f, n, &ci);
    FUZZ_CHECK(tc_cart_err_name(e)[0] == 'T');
    if (e) return;
    FUZZ_CHECK(strlen(ci.name) <= TC_CART_NAME_MAX && strlen(ci.id) <= TC_CART_ID_MAX && strlen(ci.target) <= TC_CART_ID_MAX);
    FUZZ_CHECK(!ci.cover.bits || (ci.cover.bits + (ci.cover.w + 7) / 8 * ci.cover.h <= f + ci.header_len));
    FUZZ_CHECK(tc_cart_opens(&ci, "gb") >= -1);
    file all = { f, n };
    uint8_t *chunk = fuzz_alloc(64, 4);
    uint32_t window = 0;
    tc_cart_crc_stream(&ci, file_read, &all, chunk, 64);
    if (ci.flags & TC_CART_FLAG_RANGED) {
        e = tc_cart_blocks_check(ci.header_len, ci.body_len, ci.raw_len, file_read, &all, chunk, 64, &window);
        for (uint32_t i = 0; i < 16; i++) {
            tc_block b;
            uint32_t pos = i == 15 ? ci.raw_len - 1 : (uint32_t)((uint64_t)ci.raw_len * i / 15);
            int r = tc_cart_block_at(ci.header_len, ci.body_len, ci.raw_len, file_read, &all, pos, &b);
            if (!e && ci.raw_len) FUZZ_CHECK(!r && b.off + b.stored_len <= ci.body_len && pos >= b.raw_off && pos - b.raw_off < b.raw_len && b.raw_off + b.raw_len <= ci.raw_len);
        }
    }
    tc_cart_aot_check(&ci, file_read, &all, chunk, 64);
    fuzz_free(chunk);
    if (ci.raw_len <= 2 << 20 && ci.body) {
        uint8_t *raw = fuzz_alloc(ci.raw_len, 1);
        e = tc_cart_body(&ci, raw, ci.raw_len);
        static tc_blob_table t;
        if ((!e || e == TC_CART_CRC) && !tc_cart_blobs(raw, ci.raw_len, &t))
            for (uint32_t i = 0; i < t.count; i++) FUZZ_CHECK(t.blob[i].len <= ci.raw_len && t.blob[i].off <= ci.raw_len - t.blob[i].len && t.blob[i].name + t.blob[i].name_len <= raw + ci.raw_len);
        fuzz_free(raw);
        uint32_t count;
        if (!tc_cart_packs(ci.body, ci.body_len, &count)) FUZZ_CHECK(count >= 1 && count <= 255);
    }
    machine_code(&ci, NULL);
}

static void installed(const uint8_t *f, uint32_t n) {
    file all = { f, n };
    drop();
    int r = tc_cart_install(f, n);
    if (n >= TC_CART_FIXED_LEN) {
        uint32_t h = f[10] | (uint32_t)f[11] << 8;
        if (r < 0 && h <= n) r = tc_cart_install_ranged(f, h, n, file_read, &all);
    }
    FUZZ_CHECK(strlen(tc_store_message()) < 160);
    if (r < 0) return;
    FUZZ_CHECK(stored && stored_len <= n && !memcmp(stored, f, stored_len));
    FUZZ_CHECK(tc_store_scan() == 1);
    const tc_store_entry *e = tc_store_entry_at(0);
    FUZZ_CHECK(!strcmp(e->key, stored_key));
    tc_cover_load(e, 0, 0, 0); tc_cover_load(e, 0, 150, 0); tc_cover_load(e, 0, 0, 90); tc_cover_load(e, 0, 400, 240);
    snprintf(program, sizeof program, "%s", e->type == TC_CART_DATA ? e->target : e->id);
    char name[TC_CART_NAME_MAX + 1], key[TC_STORE_KEY_MAX + 1];
    snprintf(name, sizeof name, "%s", e->name);
    snprintf(key, sizeof key, "%s", e->key);
    const uint32_t raw_len = e->raw_len;
    if (e->type != TC_CART_DATA) {
        uint32_t len; const char *k;
        const uint8_t *file = tc_store_program(program, &len, &k);
        tc_cart_info ci;
        if (file && !tc_cart_parse_header(file, len, &ci)) machine_code(&ci, k);
    } else {
        uint8_t *dst = fuzz_alloc(5000, 1);
        tc_expand_reset();
        tc_expand_launched(name);
        nnames = 0;
        tc_expand_names(on_name, NULL);
        const uint32_t real = nnames;
        if (nnames < 16) { memcpy(names[nnames], "no such", 7); name_len[nnames++] = 7; }
        for (uint32_t i = 0; i < 3 * nnames; i++) {
            const uint32_t k = i < nnames ? i : (i - nnames) / 2;
            const uint8_t *p;
            uint32_t len, sum = 0;
            char why[160] = "";
            int g = tc_expand_read(names[k], name_len[k], &p, &len, why, sizeof why);
            FUZZ_CHECK(k < real || g < 0 || name_len[k] == 7);
            if (!g) for (uint32_t b = 0; b < len; b++) sum += p[b];
            FUZZ_CHECK(sum < 0xffffffffu && strlen(why) < 160);
        }
        for (int i = 0; i < 8; i++) {
            int off = (int)(raw_len / 7 * (uint32_t)i), got = tc_data_read(i & 1 ? name : "", off, dst, 5000);
            FUZZ_CHECK(got >= -1 && got <= 5000);
        }
        tc_data_read(name, 0x7fffffff, dst, 5000); tc_data_read(name, -1, dst, 5000);
        fuzz_free(dst);
    }
    char save[TC_SAVE_ID_MAX + 1];
    tc_store_data_key(program, name, save);
    r = tc_cart_install(f, n);
    FUZZ_CHECK(tc_store_delete(key) >= 0 && !stored);
}

void fuzz_one(const uint8_t *data, size_t len) {
    if (len < 1) return;
    const uint32_t n = (uint32_t)len - 1;
    static tc_board small;
    small = *TC_BOARD_FIRST;
    small.pool = 12000; small.file_max = 8000; small.body_max = 20000;
    tc_board_cur = data[0] & 16 ? &small : TC_BOARD_FIRST;
    uint8_t *f = fuzz_copy(data + 1, n);
    repair(f, n, data[0]);
    parts(f, n);
    installed(f, n);
    drop();
    tc_store_release();
    fuzz_free(f);
}
