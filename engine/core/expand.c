/* A blob's stored bytes are read to the end of the scratch window and unpacked at its start, so raw_len + stored_len <= body_max is required. */
#include <stdio.h>
#include <string.h>
#include "expand.h"
#include "run.h"
#include "algo_cost.h"

typedef struct { char key[TC_STORE_KEY_MAX + 1], name[TC_CART_NAME_MAX + 1]; uint32_t file_len, version, crc, body_off, body_len, raw_len; uint8_t flags; } cand;
enum { KIND_PACKS = 1, KIND_FILES = 2 };
enum { WINDOW = 3, RECENT = 4 };

static TC_BIG_BSS cand win[WINDOW];
typedef struct { int kind; uint64_t id; cand c; } found;
static TC_BIG_BSS found recent[RECENT];
static int nwin, win_first, win_more, win_has_after, recent_next, searched;
static char want[TC_CART_ID_MAX + 1], win_after[TC_CART_NAME_MAX + 1];
static const char *file_name;
static cand *file_slot;

/* The last unpacked blob stays in the scratch window and is valid while tc_arena_scratch_epoch is unchanged. */
static TC_STATE struct { int live; uint32_t cart_crc, cart_len, off, stored_len, raw_len, crc, epoch, gen; const uint8_t *p; uint8_t name_len; uint8_t name[32]; } last;   /* name: the blob's name when it is short, so a repeated data(name) is found without reading a table (name_len 0: no name kept) */
static TC_STATE struct { int live; uint32_t crc, raw_len, from, len, epoch, gen; } file_last;

static int set_want(void) {
    const char *id = tc_program_id();
    want[0] = 0;
    if (!id || !id[0]) return 0;
    size_t n = strcspn(id, "/");
    if (n > TC_CART_ID_MAX) n = TC_CART_ID_MAX;
    memcpy(want, id, n);
    want[n] = 0;
    return 1;
}

static int ours(const uint8_t *header, uint32_t header_len, int kind, tc_cart_info *ci) {
    return !tc_cart_parse_header(header, header_len, ci) && ci->type == TC_CART_DATA && !!(ci->flags & TC_CART_FLAG_PACKS) == (kind == KIND_PACKS) && !strcmp(ci->target, want);
}

static void keep(cand *c, const char *key, const tc_cart_info *ci, uint32_t file_len) {
    *c = (cand){.file_len = file_len, .version = ci->version, .crc = ci->crc32, .body_off = ci->header_len, .body_len = ci->body_len, .raw_len = ci->raw_len, .flags = ci->flags};
    snprintf(c->key, sizeof c->key, "%s", key);
    snprintf(c->name, sizeof c->name, "%s", ci->name);
}

static void on_pack(const char *key, int builtin, const uint8_t *header, uint32_t header_len, uint32_t file_len) {
    tc_cart_info ci;
    (void)builtin;
    if (!ours(header, header_len, KIND_PACKS, &ci) || (win_has_after && strcmp(ci.name, win_after) <= 0)) return;
    for (int i = 0; i < nwin; i++) if (!strcmp(win[i].name, ci.name)) {
        if (ci.version > win[i].version) keep(&win[i], key, &ci, file_len);
        return;
    }
    cand c;
    keep(&c, key, &ci, file_len);
    int at = nwin;
    if (nwin == WINDOW) { win_more = 1; if (strcmp(c.name, win[nwin - 1].name) >= 0) return; at = nwin - 1; } else nwin++;
    win[at] = c;
    for (; at > 0 && strcmp(win[at].name, win[at - 1].name) < 0; at--) { cand t = win[at]; win[at] = win[at - 1]; win[at - 1] = t; }
}

static void fill_window(const char *after) {
    nwin = 0;
    win_more = 0;
    win_first = !after;
    win_has_after = after != NULL;
    if (after) snprintf(win_after, sizeof win_after, "%s", after);
    if (set_want()) tc_host_store_list(on_pack);
}

static int walk(int (*fn)(const cand *c, void *ctx), void *ctx) {
    char after[TC_CART_NAME_MAX + 1];
    searched = 0;
    if (!win_first) fill_window(NULL);
    for (;;) {
        for (int i = 0; i < nwin; i++) {
            searched++;
            int r = fn(&win[i], ctx);
            if (r) return r;
        }
        if (!win_more) return 0;
        snprintf(after, sizeof after, "%s", win[nwin - 1].name);
        fill_window(after);
    }
}

static void on_file(const char *key, int builtin, const uint8_t *header, uint32_t header_len, uint32_t file_len) {
    tc_cart_info ci;
    (void)builtin;
    if (!ours(header, header_len, KIND_FILES, &ci) || strcmp(ci.name, file_name)) return;
    if (!file_slot->key[0] || ci.version > file_slot->version) keep(file_slot, key, &ci, file_len);
}

static uint64_t name_id(const uint8_t *s, uint32_t n) {
    uint64_t h = 14695981039346656037u;
    for (uint32_t i = 0; i < n; i++) h = (h ^ s[i]) * 1099511628211u;
    return h;
}

static int recent_at(int kind, uint64_t id) {
    for (int i = 0; i < RECENT; i++) if (recent[i].kind == kind && recent[i].id == id) return i;
    return -1;
}

static found *recent_slot(int kind, uint64_t id) {
    int i = recent_at(kind, id);
    if (i < 0) { i = recent_next; recent_next = (recent_next + 1) % RECENT; }
    memset(&recent[i], 0, sizeof recent[i]);
    recent[i].kind = kind;
    recent[i].id = id;
    return &recent[i];
}

/* Returns the table of cart c at the end of the scratch window, or NULL on a read error. Valid until the next use of the window. */
static const uint8_t *table_of(const cand *c, uint32_t *count, uint32_t *len) {
    const uint32_t cap = tc_board_now()->body_max;
    uint32_t n = c->body_len < TC_PACK_TABLE_MAX ? c->body_len : TC_PACK_TABLE_MAX, table;
    if (c->body_off + c->body_len != c->file_len || n > cap) return NULL;
    uint32_t held = last.live ? last.raw_len : 0;
    if (file_last.live && file_last.len > held) held = file_last.len;
    uint8_t *at;
    if (held > cap - n) { last.live = 0; file_last.live = 0; at = tc_arena_scratch() + (cap - n); }
    else at = tc_arena_blocks()->scratch + (cap - n);
    if (tc_host_store_read_at(c->key, c->body_off, at, n) != (int32_t)n || tc_cart_packs_in(at, n, c->body_len, count, &table)) return NULL;
    *len = table;
    tc_algo_units(TC_EXPAND_TABLE + (uint64_t)*count * TC_EXPAND_TABLE_ENTRY);
    return at;
}

static TC_BIG_BSS cand instruments;
static TC_STATE char launched[TC_CART_NAME_MAX + 1];
/* The call from launch.c also links this file into firmware. Otherwise the weak tc_expand_* in lua_blob.c satisfy all other references. */
void tc_expand_reset(void) { nwin = 0; win_first = 0; win_more = 0; searched = 0; memset(recent, 0, sizeof recent); recent_next = 0; last.live = 0; file_last.live = 0; launched[0] = 0; instruments.key[0] = 0; }

int tc_expand_carts(void) { return searched; }

typedef struct { void (*name)(void *, const uint8_t *, uint32_t); void *ctx; int total; } names_ctx;

static int names_of(const cand *c, void *ctx) {
    names_ctx *nc = ctx;
    uint32_t n, tl;
    const uint8_t *table = table_of(c, &n, &tl);
    for (uint32_t i = 0, pos = 0; table && i < n; i++) {
        tc_pack p;
        if (tc_cart_pack_next(table, tl, &pos, &p)) break;
        nc->name(nc->ctx, p.name, p.name_len);
        nc->total++;
    }
    return 0;
}

int tc_expand_names(void (*name)(void *, const uint8_t *, uint32_t), void *ctx) {
    names_ctx nc = {name, ctx, 0};
    walk(names_of, &nc);
    return nc.total;
}

typedef struct { const uint8_t *name; uint32_t nl; const uint8_t **out; uint32_t *len; char *why; unsigned why_len; int res; cand hit; } read_ctx;

static int blob_in(const cand *c, read_ctx *r) {
    uint32_t n, tl;
    const uint8_t *table = table_of(c, &n, &tl);
    for (uint32_t i = 0, pos = 0; table && i < n; i++) {
        tc_pack p;
        if (tc_cart_pack_next(table, tl, &pos, &p)) break;
        if (p.name_len != r->nl || memcmp(p.name, r->name, r->nl)) continue;
        uint32_t cap = tc_board_now()->body_max;
        if ((uint64_t)p.raw_len + p.stored_len > cap) {
            snprintf(r->why, r->why_len, "no memory: the blob is %u bytes (%u stored) in cart '%s': together they must fit the %u bytes of the scratch window", (unsigned)p.raw_len, (unsigned)p.stored_len, c->name, (unsigned)cap);
            return -2;
        }
        if (last.live && last.cart_crc == c->crc && last.cart_len == c->file_len && last.off == p.off && last.stored_len == p.stored_len && last.crc == p.crc32 && last.epoch == tc_arena_scratch_epoch() && last.gen == tc_arena_blocks()->gen) {
            *r->out = last.p;
            *r->len = p.raw_len;
            return 0;
        }
        uint8_t *dst = tc_arena_scratch(), *stored = dst + (cap - p.stored_len);
        if (tc_host_store_read_at(c->key, c->body_off + p.off, stored, p.stored_len) != (int32_t)p.stored_len) { snprintf(r->why, r->why_len, "the data cart '%s' cannot be read", c->name); return -2; }
        tc_pack local = p;
        local.off = 0;
        int e = tc_cart_pack_read(stored, p.stored_len, &local, dst, cap);
        if (e) { snprintf(r->why, r->why_len, "the data cart '%s' is damaged (%s)", c->name, tc_cart_err_name(e)); return -2; }
        tc_algo_units((uint64_t)p.stored_len * TC_EXPAND_READ_BYTE + (uint64_t)p.raw_len * TC_EXPAND_CRC_BYTE + (p.method == 1 ? (uint64_t)p.raw_len * TC_EXPAND_INFLATE_OUT + (uint64_t)p.stored_len * TC_EXPAND_INFLATE_IN : 0));
        last.live = 1; last.cart_crc = c->crc; last.cart_len = c->file_len; last.off = p.off; last.stored_len = p.stored_len; last.raw_len = p.raw_len; last.name_len = r->nl <= sizeof last.name ? (uint8_t)r->nl : 0; if (last.name_len) memcpy(last.name, r->name, r->nl); last.crc = p.crc32; last.epoch = tc_arena_scratch_epoch(); last.gen = tc_arena_blocks()->gen; last.p = dst;
        *r->out = dst;
        *r->len = p.raw_len;
        return 0;
    }
    return -1;
}

static int blob_of(const cand *c, void *ctx) {
    read_ctx *r = ctx;
    r->res = blob_in(c, r);
    if (r->res == 0) r->hit = *c;
    return r->res != -1;
}

int tc_expand_read(const uint8_t *name, uint32_t nl, const uint8_t **out, uint32_t *len, char *why, unsigned why_len) {
    if (last.live && last.name_len == nl && nl && !memcmp(last.name, name, nl) && last.epoch == tc_arena_scratch_epoch() && last.gen == tc_arena_blocks()->gen) {
        *out = last.p;
        *len = last.raw_len;
        return 0;
    }
    read_ctx r = {.name = name, .nl = nl, .out = out, .len = len, .why = why, .why_len = why_len, .res = -1};
    const uint64_t id = name_id(name, nl);
    const int at = recent_at(KIND_PACKS, id);
    if (at >= 0) {
        if (!recent[at].c.key[0]) return -1;
        r.res = blob_in(&recent[at].c, &r);
        if (r.res != -1) return r.res;
        recent[at].kind = 0;
    }
    walk(blob_of, &r);
    if (r.res == -2) return -2;
    found *f = recent_slot(KIND_PACKS, id);
    if (r.res == 0) f->c = r.hit;
    return r.res;
}

int tc_instrument_read(const char *name, const uint8_t **p, uint32_t *len) {
    uint8_t h[TC_CART_FIXED_LEN + 3 + TC_CART_NAME_MAX + 2 * TC_CART_ID_MAX];
    char file[TC_CART_ID_MAX + 8], why[200];
    if (!instruments.key[0]) {
        tc_cart_info ci;
        if (tc_host_store_read_at(TC_STORE_INSTRUMENTS, 0, h, TC_CART_FIXED_LEN) != TC_CART_FIXED_LEN) return -2;
        const uint32_t hl = h[10] | (uint32_t)h[11] << 8;
        if (hl > sizeof h || tc_host_store_read_at(TC_STORE_INSTRUMENTS, 0, h, hl) != (int32_t)hl || tc_cart_parse_header(h, hl, &ci) || !(ci.flags & TC_CART_FLAG_PACKS)) return -2;
        keep(&instruments, TC_STORE_INSTRUMENTS, &ci, ci.header_len + ci.body_len);
    }
    const int n = snprintf(file, sizeof file, "%s.xmi", name);
    if (n >= (int)sizeof file) return -1;
    read_ctx r = {.name = (const uint8_t *)file, .nl = (uint32_t)n, .out = p, .len = len, .why = why, .why_len = sizeof why};
    const int res = blob_in(&instruments, &r);
    if (!res) last.name_len = 0;                              /* data(name) matches the last blob by name only. This blob does not belong to the program, so the name is cleared. */
    return res;
}

void tc_expand_launched(const char *name) { snprintf(launched, sizeof launched, "%s", name); }

/* Raw bodies are read from the cart file. Deflated bodies are inflated whole or by block. The CRC-32 is checked at install. */
static const cand *file_cart(const char *name) {
    if (!name[0]) name = launched;
    if (!name[0]) return NULL;
    const uint64_t id = name_id((const uint8_t *)name, (uint32_t)strlen(name));
    const int at = recent_at(KIND_FILES, id);
    if (at >= 0 && !strcmp(recent[at].c.name, name)) return recent[at].c.key[0] ? &recent[at].c : NULL;
    found *f = recent_slot(KIND_FILES, id);
    snprintf(f->c.name, sizeof f->c.name, "%s", name);
    file_name = name;
    file_slot = &f->c;
    if (set_want()) tc_host_store_list(on_file);
    return f->c.key[0] ? &f->c : NULL;
}

static int inflated_at(const cand *c, uint32_t off) {
    return file_last.live && file_last.crc == c->crc && file_last.raw_len == c->raw_len && off >= file_last.from && off - file_last.from < file_last.len
        && file_last.epoch == tc_arena_scratch_epoch() && file_last.gen == tc_arena_blocks()->gen;
}

static void inflated_set(const cand *c, uint32_t from, uint32_t len) {
    file_last.live = 1; file_last.crc = c->crc; file_last.raw_len = c->raw_len; file_last.from = from; file_last.len = len; file_last.epoch = tc_arena_scratch_epoch(); file_last.gen = tc_arena_blocks()->gen;
}

static int inflated_range(const cand *c, uint32_t off, uint8_t *dst, uint32_t n) {
    uint32_t cap = tc_board_now()->body_max;
    if ((uint64_t)c->raw_len + c->file_len > cap) return -1;
    if (!inflated_at(c, off)) {
        uint8_t *raw = tc_arena_scratch();
        uint8_t *file = raw + (cap - c->file_len);
        tc_cart_info ci;
        file_last.live = 0;
        if (tc_host_store_read_at(c->key, 0, file, c->file_len) != (int32_t)c->file_len || tc_cart_parse(file, c->file_len, &ci) || tc_cart_body(&ci, raw, cap)) return -1;
        tc_algo_units((uint64_t)c->file_len * TC_EXPAND_READ_BYTE + (uint64_t)c->raw_len * (TC_EXPAND_CRC_BYTE + TC_EXPAND_INFLATE_OUT) + (uint64_t)c->body_len * TC_EXPAND_INFLATE_IN);
        inflated_set(c, 0, c->raw_len);
    }
    memcpy(dst, tc_arena_blocks()->scratch + off, n);
    return (int)n;
}

static int32_t key_read(void *key, uint32_t off, uint8_t *dst, uint32_t n) { return tc_host_store_read_at(key, off, dst, n); }

static int make_block(const cand *c, const tc_block *b) {
    const uint32_t cap = tc_board_now()->body_max;
    tc_inflate_res r;
    if ((uint64_t)b->raw_len + b->stored_len > cap) return -1;
    uint8_t *raw = tc_arena_scratch(), *stored = raw + (cap - b->stored_len);
    file_last.live = 0;
    if (tc_host_store_read_at(c->key, c->body_off + b->off, stored, b->stored_len) != (int32_t)b->stored_len
        || tc_inflate(stored, b->stored_len, raw, b->raw_len, &r) || r.out_len != b->raw_len || r.in_used != b->stored_len) return -1;
    tc_algo_units((uint64_t)b->stored_len * (TC_EXPAND_READ_BYTE + TC_EXPAND_INFLATE_IN) + (uint64_t)b->raw_len * TC_EXPAND_INFLATE_OUT);
    inflated_set(c, b->raw_off, b->raw_len);
    return 0;
}

static int blocks_range(const cand *c, uint32_t off, uint8_t *dst, uint32_t n) {
    for (uint32_t done = 0; done < n;) {
        const uint32_t at = off + done;
        uint32_t take, from;
        const uint8_t *src;
        if (inflated_at(c, at)) {
            from = file_last.from;
            take = file_last.len - (at - from);
            src = tc_arena_blocks()->scratch + (at - from);
        } else {
            tc_block b;
            if (tc_cart_block_at(c->body_off, c->body_len, c->raw_len, key_read, (void *)c->key, at, &b)) return -1;
            from = b.raw_off;
            take = b.raw_len - (at - from);
            if (b.stored_len == b.raw_len) {
                if (take > n - done) take = n - done;
                if (tc_host_store_read_at(c->key, c->body_off + b.off + (at - from), dst + done, take) != (int32_t)take) return -1;
                tc_algo_units((uint64_t)take * TC_EXPAND_READ_BYTE);
                done += take;
                continue;
            }
            if (make_block(c, &b)) return -1;
            src = tc_arena_blocks()->scratch + (at - from);
        }
        if (take > n - done) take = n - done;
        memcpy(dst + done, src, take);
        done += take;
    }
    return (int)n;
}

int tc_data_read(const char *name, int off, uint8_t *dst, int len) {
    const cand *c = off < 0 ? NULL : file_cart(name);
    if (!c) return -1;
    if (len <= 0 || (uint32_t)off >= c->raw_len) return 0;
    uint32_t n = c->raw_len - (uint32_t)off < (uint32_t)len ? c->raw_len - (uint32_t)off : (uint32_t)len;
    if (c->flags & TC_CART_FLAG_DEFLATE) return (c->flags & TC_CART_FLAG_RANGED) ? blocks_range(c, (uint32_t)off, dst, n) : inflated_range(c, (uint32_t)off, dst, n);
    if (c->body_off + c->body_len != c->file_len || tc_host_store_read_at(c->key, c->body_off + (uint32_t)off, dst, n) != (int32_t)n) return -1;
    tc_algo_units((uint64_t)n * TC_EXPAND_READ_BYTE);
    return (int)n;
}
