/* Snapshot writer and checking reader. All state stays on the stack because a restore overwrites the statics of the core. */
#include <stddef.h>
#include <string.h>
#include "hib.h"
#include "hib_lz.h"
#include "hib_df.h"
#include "cart.h"

enum { MAGIC = 0x42483954u, VERSION = 1, BLOCK = 4096 };
typedef struct {
    uint32_t magic, version;
    uint8_t key[TC_HIB_KEY];
    uint32_t nregions, body_len, body_crc, user_len, codec;
    struct { uint32_t len, mode; } reg[TC_HIB_REGIONS_MAX];
    uint8_t user[TC_HIB_USER_MAX];
    uint32_t hdr_crc;
} header;

static int unpack_df(uint8_t *dst, uint32_t n, const uint8_t *src, uint32_t clen) {
    tc_inflate_res res;
    return tc_inflate(src, clen, dst, n, &res) || res.out_len != n;
}

static uint32_t page_count(uint32_t len) { return (len + TC_HIB_PAGE - 1) / TC_HIB_PAGE; }
static uint32_t page_len(uint32_t len, uint32_t p) { uint32_t rest = len - p * TC_HIB_PAGE; return rest < TC_HIB_PAGE ? rest : TC_HIB_PAGE; }

static uint32_t page_hash(const uint8_t *p, uint32_t n) {
    uint32_t h = 2166136261u, w;
    for (; n >= 4; n -= 4, p += 4) { memcpy(&w, p, 4); h = (h ^ w) * 16777619u; h ^= h >> 15; }
    for (; n; n--, p++) h = (h ^ *p) * 16777619u;
    return h;
}

static int all_zero(const uint8_t *p, uint32_t n) {
    for (; n; n--, p++) if (*p) return 0;
    return 1;
}

uint32_t tc_hib_pages(const tc_hib_region *r, int n) {
    uint32_t t = 0;
    for (int i = 0; i < n; i++) if (r[i].mode == TC_HIB_DIFF) t += page_count(r[i].len);
    return t;
}

void tc_hib_baseline(const tc_hib_region *r, int n, uint32_t *tab) {
    for (int i = 0; i < n; i++) {
        if (r[i].mode != TC_HIB_DIFF) continue;
        for (uint32_t p = 0, c = page_count(r[i].len); p < c; p++) *tab++ = page_hash(r[i].base + p * TC_HIB_PAGE, page_len(r[i].len, p));
    }
}

typedef struct {
    const tc_hib_io *io;
    uint8_t buf[BLOCK];
    uint32_t fill, total, crc, written, expect;
    int dry, failed, codec;
} sink;

static void emit(sink *s, const void *src, uint32_t n) {
    const uint8_t *p = src;
    s->total += n;
    if (s->dry || s->failed) return;
    s->crc = tc_crc32_update(s->crc, p, n);
    while (n) {
        uint32_t k = BLOCK - s->fill < n ? BLOCK - s->fill : n;
        memcpy(s->buf + s->fill, p, k);
        s->fill += k; p += k; n -= k;
        if (s->fill == BLOCK) {
            if (s->io->write(s->io->ctx, BLOCK + s->written, s->buf, BLOCK)) { s->failed = 1; return; }
            s->written += BLOCK;
            s->fill = 0;
            if (s->io->progress) s->io->progress(s->io->ctx, s->written, s->expect);
        }
    }
}

static int flush(sink *s) {
    if (s->dry || s->failed) return !s->failed ? 0 : -1;
    if (s->fill) {
        memset(s->buf + s->fill, 0xFF, BLOCK - s->fill);
        if (s->io->write(s->io->ctx, BLOCK + s->written, s->buf, BLOCK)) return -1;
        s->written += s->fill;
        s->fill = 0;
    }
    if (s->io->progress) s->io->progress(s->io->ctx, s->expect, s->expect);
    return 0;
}

static int stored(const tc_hib_region *r, uint32_t p, const uint32_t *tab) {
    const uint8_t *b = r->base + p * TC_HIB_PAGE;
    uint32_t n = page_len(r->len, p);
    return r->mode == TC_HIB_DIFF ? page_hash(b, n) != tab[p] : !all_zero(b, n);
}

static void emit_run(sink *s, const uint8_t *p, uint32_t bytes) {
    uint8_t coded[TC_HIB_LZ_BOUND];
    for (uint32_t off = 0, k; off < bytes; off += k) {
        k = bytes - off < TC_HIB_LZ_CHUNK ? bytes - off : TC_HIB_LZ_CHUNK;
        const uint32_t c = s->codec == TC_HIB_DEFLATE ? tc_hib_df_pack(coded, p + off, k) : tc_hib_lz_pack(coded, p + off, k);
        const uint16_t len = (uint16_t)(c ? c : k);
        emit(s, &len, 2);
        emit(s, c ? coded : p + off, len);
    }
}

static void emit_body(sink *s, const tc_hib_region *r, int n, const uint32_t *baseline, tc_hib_stats *st) {
    uint32_t pages = tc_hib_pages(r, n);
    const uint32_t *tab = baseline;
    emit(s, baseline, pages * 4);
    for (int i = 0; i < n; i++) {
        uint32_t c = page_count(r[i].len), p = 0;
        while (p < c) {
            if (!stored(&r[i], p, tab)) { p++; continue; }
            uint32_t q = p + 1;
            while (q < c && stored(&r[i], q, tab)) q++;
            uint32_t run[2] = { p, q - p };
            emit(s, run, 8);
            uint32_t bytes = (q - p) * TC_HIB_PAGE;
            if (q == c) bytes = r[i].len - p * TC_HIB_PAGE;
            emit_run(s, r[i].base + p * TC_HIB_PAGE, bytes);
            if (st) { st->pages_saved += q - p; st->raw_bytes += bytes; }
            p = q;
        }
        uint32_t end[2] = { 0, 0 };
        emit(s, end, 8);
        if (st) st->pages_total += c;
        if (r[i].mode == TC_HIB_DIFF) tab += c;
    }
}

int tc_hib_save(const tc_hib_io *io, const tc_hib_region *r, int n, const uint32_t *baseline, const uint8_t key[TC_HIB_KEY], const void *user, uint32_t user_len, tc_hib_stats *st) {
    if (n < 1 || n > TC_HIB_REGIONS_MAX || user_len > TC_HIB_USER_MAX) return TC_HIB_LAYOUT;
    static const tc_hib_stats zero;
    if (st) *st = zero;
    sink s;
    memset(&s, 0, sizeof s);
    s.io = io;
    s.dry = 1;
    emit_body(&s, r, n, baseline, NULL);
    if (io->limit && BLOCK + s.total > io->limit) {
        const uint32_t lz4 = s.total;
        s.codec = TC_HIB_DEFLATE;
        s.total = 0;
        emit_body(&s, r, n, baseline, NULL);
        if (s.total >= lz4) { s.codec = TC_HIB_LZ4; s.total = lz4; }
    }
    uint32_t body = s.total;
    if (st) { st->bytes = BLOCK + body; st->codec = s.codec; }
    if (io->limit && BLOCK + body > io->limit) return TC_HIB_TOO_BIG;
    s.dry = 0; s.total = 0; s.crc = 0; s.expect = body;
    if (io->erase(io->ctx, 0, BLOCK + (body + BLOCK - 1) / BLOCK * BLOCK)) return TC_HIB_IO;
    emit_body(&s, r, n, baseline, st);
    if (flush(&s)) return TC_HIB_IO;
    header h;
    memset(&h, 0xFF, sizeof h);
    h.magic = MAGIC; h.version = VERSION;
    memcpy(h.key, key, TC_HIB_KEY);
    h.nregions = (uint32_t)n; h.body_len = body; h.body_crc = s.crc; h.user_len = user_len; h.codec = (uint32_t)s.codec;
    for (int i = 0; i < n; i++) { h.reg[i].len = r[i].len; h.reg[i].mode = r[i].mode; }
    memset(h.user, 0, sizeof h.user);
    memcpy(h.user, user, user_len);
    h.hdr_crc = tc_crc32_update(0, (const uint8_t *)&h, offsetof(header, hdr_crc));
    memset(s.buf, 0xFF, BLOCK);
    memcpy(s.buf, &h, sizeof h);
    if (io->write(io->ctx, 0, s.buf, BLOCK)) return TC_HIB_IO;
    return TC_HIB_OK;
}

static int read_header(const tc_hib_io *io, header *h) {
    if (io->read(io->ctx, 0, h, sizeof *h)) return TC_HIB_IO;
    if (h->magic != MAGIC || h->version != VERSION || h->hdr_crc != tc_crc32_update(0, (const uint8_t *)h, offsetof(header, hdr_crc))) return TC_HIB_NONE;
    return h->nregions <= TC_HIB_REGIONS_MAX && h->user_len <= TC_HIB_USER_MAX && h->codec <= TC_HIB_DEFLATE ? TC_HIB_OK : TC_HIB_NONE;
}

int tc_hib_peek(const tc_hib_io *io, const uint8_t key[TC_HIB_KEY], void *user, uint32_t *user_len) {
    header h;
    int e = read_header(io, &h);
    if (e) return e;
    if (memcmp(h.key, key, TC_HIB_KEY)) return TC_HIB_KEY_MISMATCH;
    memcpy(user, h.user, h.user_len);
    *user_len = h.user_len;
    return TC_HIB_OK;
}

uint32_t tc_hib_size(const tc_hib_io *io) {
    header h;
    return read_header(io, &h) ? 0 : BLOCK + h.body_len;
}

int tc_hib_load(const tc_hib_io *io, const tc_hib_region *r, int n, const uint32_t *baseline_now, const uint8_t key[TC_HIB_KEY], void *user, uint32_t *user_len) {
    header h;
    int e = read_header(io, &h);
    if (e) return e;
    if (memcmp(h.key, key, TC_HIB_KEY)) return TC_HIB_KEY_MISMATCH;
    if ((int)h.nregions != n) return TC_HIB_LAYOUT;
    for (int i = 0; i < n; i++) if (h.reg[i].len != r[i].len || h.reg[i].mode != r[i].mode) return TC_HIB_LAYOUT;
    uint8_t buf[BLOCK];
    uint32_t crc = 0;                                           /* Read and check the whole body before overwriting anything. */
    for (uint32_t off = 0; off < h.body_len; off += BLOCK) {
        uint32_t k = h.body_len - off < BLOCK ? h.body_len - off : BLOCK;
        if (io->read(io->ctx, BLOCK + off, buf, k)) return TC_HIB_IO;
        crc = tc_crc32_update(crc, buf, k);
    }
    if (crc != h.body_crc) return TC_HIB_CRC;
    uint32_t pages = tc_hib_pages(r, n), at = BLOCK;
    for (uint32_t off = 0; off < pages * 4; off += 4) {
        uint32_t stored_hash;
        if (io->read(io->ctx, at + off, &stored_hash, 4)) return TC_HIB_IO;
        if (stored_hash != baseline_now[off / 4]) return TC_HIB_BASELINE;
    }
    at += pages * 4;
    for (int i = 0; i < n; i++) {
        if (r[i].mode == TC_HIB_WHOLE) memset(r[i].base, 0, r[i].len);
        for (;;) {
            uint32_t run[2];
            if (io->read(io->ctx, at, run, 8)) return TC_HIB_IO;
            at += 8;
            if (!run[1]) break;
            uint32_t bytes = run[1] * TC_HIB_PAGE;
            if (run[0] + run[1] == page_count(r[i].len)) bytes = r[i].len - run[0] * TC_HIB_PAGE;
            if (run[0] >= page_count(r[i].len) || run[0] * TC_HIB_PAGE + bytes > r[i].len) return TC_HIB_CRC;
            uint8_t *dst = r[i].base + run[0] * TC_HIB_PAGE;
            for (uint32_t off = 0, k; off < bytes; off += k) {
                k = bytes - off < TC_HIB_LZ_CHUNK ? bytes - off : TC_HIB_LZ_CHUNK;
                uint16_t len;
                if (io->read(io->ctx, at, &len, 2)) return TC_HIB_IO;
                at += 2;
                if (len > k || len == 0) return TC_HIB_CRC;
                if (len == k) { if (io->read(io->ctx, at, dst + off, k)) return TC_HIB_IO; }
                else if (io->read(io->ctx, at, buf, len)) return TC_HIB_IO;
                else if (h.codec == TC_HIB_DEFLATE ? unpack_df(dst + off, k, buf, len) : tc_hib_lz_unpack(dst + off, k, buf, len)) return TC_HIB_CRC;
                at += len;
            }
            if (io->progress) io->progress(io->ctx, at - BLOCK, h.body_len);
        }
    }
    if (user) memcpy(user, h.user, h.user_len);
    if (user_len) *user_len = h.user_len;
    return TC_HIB_OK;
}

int tc_hib_invalidate(const tc_hib_io *io) {
    static const uint32_t dead = 0;
    return io->write(io->ctx, 0, &dead, 4) ? -1 : 0;
}
