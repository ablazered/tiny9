#include "cart.h"

#define MIN_HEADER (TC_CART_FIXED_LEN + 3u)

static uint32_t rd16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }
static uint32_t rd32(const uint8_t *p) { return rd16(p) | rd16(p + 2) << 16; }

/* tools/pack.py has the same list of rejected code points (docs/cart.md). */
static int name_cp_ok(uint32_t cp) {
    if (cp < 0x20 || (cp >= 0x7f && cp <= 0x9f) || (cp >= 0xd800 && cp <= 0xdfff)) return 0;
    if (cp == 0x61c || cp == 0x200e || cp == 0x200f || cp == 0xfeff || cp == 0xfffe || cp == 0xffff) return 0;
    return !((cp >= 0x2028 && cp <= 0x202e) || (cp >= 0x2066 && cp <= 0x2069));
}

static int text_ok(const uint8_t *p, uint32_t n, int nl) {
    for (uint32_t i = 0; i < n;) {
        uint32_t c = p[i], cp, extra;
        if (c < 0x80) { cp = c; extra = 0; }
        else if (c >= 0xc2 && c <= 0xdf) { cp = c & 0x1f; extra = 1; }
        else if (c >= 0xe0 && c <= 0xef) { cp = c & 0x0f; extra = 2; }
        else if (c >= 0xf0 && c <= 0xf4) { cp = c & 0x07; extra = 3; }
        else return 0;
        if (n - i - 1 < extra) return 0;
        for (uint32_t k = 1; k <= extra; k++) {
            if ((p[i + k] & 0xc0) != 0x80) return 0;
            cp = cp << 6 | (p[i + k] & 0x3f);
        }
        if ((extra == 2 && cp < 0x800) || (extra == 3 && (cp < 0x10000 || cp > 0x10ffff))) return 0;
        if (!name_cp_ok(cp) && !(nl && cp == '\n')) return 0;
        i += 1 + extra;
    }
    return 1;
}

static int name_ok(const uint8_t *p, uint32_t n) { return text_ok(p, n, 0); }

static int id_ok(uint8_t ch) {
    return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-';
}

typedef struct { const uint8_t *p; uint32_t left; } cur_t;

static int rd_str(cur_t *c, char *dst, uint32_t cap, int is_id, uint32_t *n_out) {
    if (c->left < 1) return TC_CART_BAD_FIELD;
    uint32_t n = c->p[0];
    c->p++; c->left--;
    if (n > cap || c->left < n) return TC_CART_BAD_FIELD;
    for (uint32_t i = 0; i < n; i++) {
        if (is_id && !id_ok(c->p[i])) return TC_CART_BAD_FIELD;
        dst[i] = (char)c->p[i];
    }
    if (!is_id && !name_ok(c->p, n)) return TC_CART_BAD_FIELD;
    dst[n] = 0;
    c->p += n; c->left -= n;
    *n_out = n;
    return TC_CART_OK;
}

#include "cart_tlv.inc"

int tc_cart_parse_header(const uint8_t *buf, uint32_t len, tc_cart_info *out) {
    if (len < 4 || buf[0] != 'T' || buf[1] != 'C' || buf[2] != 'R' || buf[3] != 'T') return TC_CART_BAD_MAGIC;
    if (len < 5) return TC_CART_TRUNCATED;
    if (buf[4] < TC_CART_FORMAT_VERSION) return TC_CART_BAD_FIELD;
    if (buf[4] > TC_CART_FORMAT_VERSION) return TC_CART_TOO_NEW;
    if (len < TC_CART_FIXED_LEN) return TC_CART_TRUNCATED;
    tc_cart_info ci;
    ci.type = buf[5];
    ci.flags = buf[6];
    ci.xflags = buf[7];
    ci.min_engine = (uint16_t)rd16(buf + 8);
    ci.header_len = (uint16_t)rd16(buf + 10);
    ci.body_len = rd32(buf + 12);
    ci.raw_len = rd32(buf + 16);
    ci.crc32 = rd32(buf + 20);
    if (ci.type == 0) return TC_CART_BAD_FIELD;
    if (ci.type > TC_CART_DATA) return TC_CART_TOO_NEW;
    if (ci.flags & ~(TC_CART_FLAG_DEFLATE | TC_CART_FLAG_BLOBS | TC_CART_FLAG_PACKS | TC_CART_FLAG_DICT1 | TC_CART_FLAG_CRITICAL_TLV | TC_CART_FLAG_RANGED)) return TC_CART_TOO_NEW;
    if (ci.min_engine > TC_ENGINE_VERSION) return TC_CART_TOO_NEW;
    if (ci.header_len < MIN_HEADER || ((ci.flags & TC_CART_FLAG_BLOBS) && ci.type != TC_CART_LUA)) return TC_CART_BAD_FIELD;
    if ((ci.flags & TC_CART_FLAG_PACKS) && (ci.type != TC_CART_DATA || (ci.flags & (TC_CART_FLAG_DEFLATE | TC_CART_FLAG_BLOBS)))) return TC_CART_BAD_FIELD;
    if ((ci.flags & TC_CART_FLAG_RANGED) && (ci.type != TC_CART_DATA || (ci.flags & (TC_CART_FLAG_BLOBS | TC_CART_FLAG_PACKS | TC_CART_FLAG_DICT1)))) return TC_CART_BAD_FIELD;
    if ((ci.flags & TC_CART_FLAG_DICT1) && (ci.type != TC_CART_LUA || !(ci.flags & TC_CART_FLAG_DEFLATE))) return TC_CART_BAD_FIELD;
    if (len < ci.header_len) return TC_CART_TRUNCATED;

    cur_t c = {buf + TC_CART_FIXED_LEN, ci.header_len - TC_CART_FIXED_LEN};
    uint32_t nn, tn, in;
    int e;
    if ((e = rd_str(&c, ci.name, TC_CART_NAME_MAX, 0, &nn))) return e;
    if ((e = rd_str(&c, ci.target, TC_CART_ID_MAX, 1, &tn))) return e;
    if ((e = rd_str(&c, ci.id, TC_CART_ID_MAX, 1, &in))) return e;
    if (ci.type == TC_CART_DATA ? (tn == 0 || in != 0) : (in == 0 || tn != 0)) return TC_CART_BAD_FIELD;
    ci.version = 0;
    ci.need = (tc_cart_needs){0};
    ci.how = ci.controls = ci.difficulty = ci.made_with = ci.opens = ci.file = (tc_cart_text){0};
    ci.shelf[0] = 0;
    ci.hints = 0;
    ci.cover = (tc_cart_cover){0};
    ci.aot = (tc_cart_aot){0};
    if ((e = tlvs(&c, &ci))) return e;
    if ((ci.flags & TC_CART_FLAG_PACKS) && ci.file.n) return TC_CART_BAD_FIELD;
    if (ci.body_len > 0xffffffffu - ci.header_len || ci.aot.part_len > 0xffffffffu - ci.header_len - ci.body_len) return TC_CART_BAD_FIELD;
    if (!(ci.flags & TC_CART_FLAG_DEFLATE) && ci.body_len != ci.raw_len) return TC_CART_BAD_FIELD;
    const uint32_t loaded = ci.header_len + ci.body_len;
    ci.total_len = loaded + ci.aot.part_len;
    ci.load_len = ci.flags & TC_CART_FLAG_RANGED ? ci.header_len : loaded;
    ci.header = buf;
    ci.body = len >= loaded ? buf + ci.header_len : 0;
    ci.part = ci.aot.part_len && len >= ci.total_len ? buf + loaded : 0;
    *out = ci;
    return TC_CART_OK;
}

int tc_cart_parse(const uint8_t *buf, uint32_t len, tc_cart_info *out) {
    int e = tc_cart_parse_header(buf, len, out);
    if (e) return e;
    return out->body ? TC_CART_OK : TC_CART_TRUNCATED;
}


static uint32_t cart_crc(const tc_cart_info *ci, const uint8_t *raw) {
    static const uint8_t zero4[4];
    uint32_t c = tc_crc32_update(0, ci->header, 20);
    c = tc_crc32_update(c, zero4, 4);
    c = tc_crc32_update(c, ci->header + TC_CART_FIXED_LEN, ci->header_len - TC_CART_FIXED_LEN);
    return tc_crc32_update(c, raw, ci->raw_len);
}

int tc_cart_body(const tc_cart_info *ci, uint8_t *dst, uint32_t dst_cap) {
    if (!ci->body) return TC_CART_TRUNCATED;
    if ((ci->flags & (TC_CART_FLAG_DEFLATE | TC_CART_FLAG_RANGED)) == (TC_CART_FLAG_DEFLATE | TC_CART_FLAG_RANGED)) return TC_CART_BAD_FIELD;   /* A deflated ranged body is made of blocks: use tc_cart_block_at. */
    if (dst_cap < ci->raw_len) return TC_CART_NO_ROOM;
    if (ci->flags & TC_CART_FLAG_DEFLATE) {
        tc_inflate_res r;
        int dict = (ci->flags & TC_CART_FLAG_DICT1) != 0;
        int e = tc_inflate_dict(ci->body, ci->body_len, dst, ci->raw_len, dict ? tc_dict_v1 : 0, dict ? tc_dict_v1_len : 0, &r);
        if (e) return TC_CART_INFLATE;
        if (r.out_len != ci->raw_len || r.in_used != ci->body_len) return TC_CART_INFLATE;
    } else {
        for (uint32_t i = 0; i < ci->raw_len; i++) dst[i] = ci->body[i];
    }
    return cart_crc(ci, dst) == ci->crc32 ? TC_CART_OK : TC_CART_CRC;
}

int tc_cart_crc_stream(const tc_cart_info *ci, tc_cart_read_fn rd, void *ctx, uint8_t *chunk, uint32_t chunk_len) {
    static const uint8_t zero4[4];
    if ((ci->flags & TC_CART_FLAG_DEFLATE) && !(ci->flags & TC_CART_FLAG_RANGED)) return TC_CART_BAD_FIELD;
    uint32_t c = tc_crc32_update(0, ci->header, 20);
    c = tc_crc32_update(c, zero4, 4);
    c = tc_crc32_update(c, ci->header + TC_CART_FIXED_LEN, ci->header_len - TC_CART_FIXED_LEN);
    for (uint32_t done = 0; done < ci->body_len;) {
        uint32_t n = ci->body_len - done < chunk_len ? ci->body_len - done : chunk_len;
        if (rd(ctx, ci->header_len + done, chunk, n) != (int32_t)n) return TC_CART_TRUNCATED;
        c = tc_crc32_update(c, chunk, n);
        done += n;
    }
    return c == ci->crc32 ? TC_CART_OK : TC_CART_CRC;
}

/* Block body: block size byte at body[0], then count + 1 offsets. rd takes file offsets (header_len + position in the body). */
static int block_geometry(uint32_t raw_len, uint32_t body_len, uint32_t log2, uint32_t *count) {
    if (log2 < TC_BLOCK_LOG2_MIN || log2 > TC_BLOCK_LOG2_MAX || raw_len == 0) return TC_CART_BAD_FIELD;
    *count = (uint32_t)(((uint64_t)raw_len + (1u << log2) - 1) >> log2);
    return 1 + 4 * ((uint64_t)*count + 1) > body_len ? TC_CART_BAD_FIELD : TC_CART_OK;
}

static uint32_t block_raw(uint32_t raw_len, uint32_t log2, uint32_t count, uint32_t i) { return i + 1 < count ? 1u << log2 : raw_len - (i << log2); }

int tc_cart_blocks_check(uint32_t body_off, uint32_t body_len, uint32_t raw_len, tc_cart_read_fn rd, void *ctx, uint8_t *buf, uint32_t buf_len, uint32_t *window) {
    uint8_t log2;
    uint32_t count, prev = 0, need = 0;
    if (buf_len < 4) return TC_CART_NO_ROOM;
    if (body_len < 1) return TC_CART_BAD_FIELD;
    if (rd(ctx, body_off, &log2, 1) != 1) return TC_CART_TRUNCATED;
    int e = block_geometry(raw_len, body_len, log2, &count);
    if (e) return e;
    for (uint32_t i = 0; i <= count;) {
        uint32_t n = count + 1 - i < buf_len / 4 ? count + 1 - i : buf_len / 4;
        if (rd(ctx, body_off + 1 + 4 * i, buf, 4 * n) != (int32_t)(4 * n)) return TC_CART_TRUNCATED;
        for (uint32_t k = 0; k < n; k++, i++) {
            uint32_t at = rd32(buf + 4 * k);
            if (i == 0) { if (at != 1 + 4 * (count + 1)) return TC_CART_BAD_FIELD; }
            else {
                uint32_t raw = block_raw(raw_len, log2, count, i - 1), stored = at - prev;
                if (at <= prev || at > body_len || stored > raw) return TC_CART_BAD_FIELD;
                if (stored < raw && stored + raw > need) need = stored + raw;
            }
            prev = at;
        }
    }
    if (prev != body_len) return TC_CART_BAD_FIELD;
    if (window) *window = need;
    return TC_CART_OK;
}

int tc_cart_aot_check(const tc_cart_info *ci, tc_cart_read_fn rd, void *ctx, uint8_t *chunk, uint32_t chunk_len) {
    const uint32_t at = ci->header_len + ci->body_len, len = ci->aot.part_len;
    uint32_t c = 0;
    if (!len) return TC_CART_OK;
    for (uint32_t done = 0; done < len;) {
        uint32_t n = len - done < chunk_len ? len - done : chunk_len;
        if (rd(ctx, at + done, chunk, n) != (int32_t)n) return TC_CART_TRUNCATED;
        c = tc_crc32_update(c, chunk, n);
        done += n;
    }
    if (c != ci->aot.crc32) return TC_CART_CRC;
    return tc_cart_blocks_check(at, len, ci->aot.elf_len, rd, ctx, chunk, chunk_len, 0);
}

int tc_cart_block_at(uint32_t body_off, uint32_t body_len, uint32_t raw_len, tc_cart_read_fn rd, void *ctx, uint32_t pos, tc_block *out) {
    uint8_t log2, ent[8];
    uint32_t count;
    if (pos >= raw_len || body_len < 1 || rd(ctx, body_off, &log2, 1) != 1) return TC_CART_BAD_FIELD;
    int e = block_geometry(raw_len, body_len, log2, &count);
    if (e) return e;
    uint32_t i = pos >> log2;
    if (rd(ctx, body_off + 1 + 4 * i, ent, 8) != 8) return TC_CART_TRUNCATED;
    uint32_t a = rd32(ent), b = rd32(ent + 4), raw = block_raw(raw_len, log2, count, i);
    if (b <= a || b > body_len || b - a > raw) return TC_CART_BAD_FIELD;
    *out = (tc_block){.off = a, .stored_len = b - a, .raw_off = i << log2, .raw_len = raw};
    return TC_CART_OK;
}

static int blob_name_ok(const uint8_t *p, uint32_t n) {
    if (n == 0 || n > TC_BLOB_NAME_MAX) return 0;
    for (uint32_t i = 0; i < n; i++) {
        uint8_t c = p[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) return 0;
    }
    return 1;
}

static int same_name(const tc_blob *a, const tc_blob *b) {
    if (a->name_len != b->name_len) return 0;
    for (uint32_t i = 0; i < a->name_len; i++) if (a->name[i] != b->name[i]) return 0;
    return 1;
}

/* Table: u8 table_version (1), u8 count (1..255), u32 code_len, count x (u8 name_len, name, u32 off, u32 len), then code and blob data. */
int tc_cart_blobs(const uint8_t *raw, uint32_t raw_len, tc_blob_table *out) {
    if (raw_len < 6 || raw[0] != 1 || raw[1] == 0) return TC_CART_BAD_FIELD;
    tc_blob_table *t = out;
    t->count = raw[1];
    t->code_len = rd32(raw + 2);
    uint32_t pos = 6;
    for (uint32_t i = 0; i < t->count; i++) {
        tc_blob *b = &t->blob[i];
        if (pos >= raw_len) return TC_CART_BAD_FIELD;
        b->name_len = raw[pos++];
        if (raw_len - pos < (uint32_t)b->name_len + 8u || !blob_name_ok(raw + pos, b->name_len)) return TC_CART_BAD_FIELD;
        b->name = raw + pos;
        pos += b->name_len;
        b->off = rd32(raw + pos);
        b->len = rd32(raw + pos + 4);
        pos += 8;
    }
    t->code_off = pos;
    if (t->code_len == 0 || t->code_len > raw_len - pos) return TC_CART_BAD_FIELD;
    uint32_t data = pos + t->code_len;
    for (uint32_t i = 0; i < t->count; i++) {
        const tc_blob *b = &t->blob[i];
        if (b->len == 0 || b->off < data || b->off > raw_len || b->len > raw_len - b->off) return TC_CART_BAD_FIELD;
        for (uint32_t j = 0; j < i; j++) {
            const tc_blob *o = &t->blob[j];
            if (same_name(b, o) || (b->off < o->off + o->len && o->off < b->off + b->len)) return TC_CART_BAD_FIELD;
        }
    }
    return TC_CART_OK;
}

static tc_pack pack_at_pos(const uint8_t *b, uint32_t *pos) {
    const uint32_t nl = b[*pos];
    const uint8_t *name = b + *pos + 1, *v = name + nl;
    *pos += nl + 18;
    return (tc_pack){name, (uint8_t)nl, v[0], rd32(v + 1), rd32(v + 5), rd32(v + 9), rd32(v + 13)};
}
int tc_cart_pack_next(const uint8_t *b, uint32_t len, uint32_t *pos, tc_pack *out) {
    if (!*pos) *pos = 2;
    if (*pos >= len || len - *pos < b[*pos] + 18u || !blob_name_ok(b + *pos + 1, b[*pos])) return TC_CART_BAD_FIELD;
    *out = pack_at_pos(b, pos);
    return TC_CART_OK;
}
int tc_cart_packs_in(const uint8_t *b, uint32_t avail, uint32_t len, uint32_t *count, uint32_t *table_len) {
    if (avail < 2 || b[0] != 1 || b[1] == 0) return TC_CART_BAD_FIELD;
    const uint32_t n = b[1];
    uint32_t table = 0, pos = 2;
    tc_pack p;
    for (uint32_t i = 0; i < n; i++) if (tc_cart_pack_next(b, avail, &table, &p)) return TC_CART_BAD_FIELD;
    for (uint32_t i = 0; i < n; i++) {
        p = pack_at_pos(b, &pos);
        if (p.method > 1 || p.raw_len == 0 || p.stored_len == 0 || (p.method == 0 && p.stored_len != p.raw_len)) return TC_CART_BAD_FIELD;
        if (p.off < table || p.off > len || p.stored_len > len - p.off) return TC_CART_BAD_FIELD;
        for (uint32_t j = 0, at = 2; j < i; j++) {
            const tc_pack o = pack_at_pos(b, &at);
            const tc_blob x = {p.name, p.name_len, 0, 0}, y = {o.name, o.name_len, 0, 0};
            if (same_name(&x, &y) || (p.off < o.off + o.stored_len && o.off < p.off + p.stored_len)) return TC_CART_BAD_FIELD;
        }
    }
    *count = n;
    if (table_len) *table_len = table;
    return TC_CART_OK;
}
int tc_cart_packs(const uint8_t *b, uint32_t len, uint32_t *count) { return tc_cart_packs_in(b, len, len, count, 0); }

int tc_cart_pack_read(const uint8_t *b, uint32_t len, const tc_pack *p, uint8_t *dst, uint32_t cap) {
    if (p->off > len || p->stored_len > len - p->off) return TC_CART_BAD_FIELD;
    if (cap < p->raw_len) return TC_CART_NO_ROOM;
    if (p->method == 1) {
        tc_inflate_res r;
        if (tc_inflate(b + p->off, p->stored_len, dst, p->raw_len, &r) || r.out_len != p->raw_len || r.in_used != p->stored_len) return TC_CART_INFLATE;
    } else for (uint32_t i = 0; i < p->raw_len; i++) dst[i] = b[p->off + i];
    return tc_crc32_update(0, dst, p->raw_len) == p->crc32 ? TC_CART_OK : TC_CART_CRC;
}

const char *tc_cart_err_name(int err) {
    switch ((tc_cart_err)err) {
    case TC_CART_OK: return "TC_CART_OK";
    case TC_CART_BAD_MAGIC: return "TC_CART_BAD_MAGIC";
    case TC_CART_TRUNCATED: return "TC_CART_TRUNCATED";
    case TC_CART_TOO_NEW: return "TC_CART_TOO_NEW";
    case TC_CART_BAD_FIELD: return "TC_CART_BAD_FIELD";
    case TC_CART_CRC: return "TC_CART_CRC";
    case TC_CART_INFLATE: return "TC_CART_INFLATE";
    case TC_CART_NO_ROOM: return "TC_CART_NO_ROOM";
    }
    return "TC_CART_UNKNOWN";
}
