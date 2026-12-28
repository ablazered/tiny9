/* Builds .t9 carts (docs/cart.md) and base64url or base32768 share text. Lua carts have the same bytes as carts from tools/pack.py. */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "tinyk.h"
#include "cart.h"
#include "help.h"

static int ieq(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) if (tolower((unsigned char)a[i]) != b[i]) return 0;
    return 1;
}
static void clip_utf8(char *s, size_t max) {
    if (strlen(s) <= max) return;
    while (max > 0 && ((unsigned char)s[max] & 0xC0) == 0x80) max--;
    s[max] = 0;
}
/* `-- id:` / `-- name:` in the comment lines at the top, else a hash of the source (web/mygame.js metaOf) */
void src_identity(const char *src, size_t n, char *id, size_t idn, char *name, size_t namen) {
    char fid[256] = "", fname[256] = "";
    int have_id = 0, have_name = 0, line = 0;
    const char *p = src, *end = src + n;
    while (p < end && line++ < 20) {
        const char *e = memchr(p, '\n', (size_t)(end - p)); if (!e) e = end;
        const char *q = p; while (q < e && isspace((unsigned char)*q)) q++;
        if (q == e) { p = e + 1; continue; }
        if (e - q < 2 || q[0] != '-' || q[1] != '-') break;
        q += 2; while (q < e && isspace((unsigned char)*q)) q++;
        int isid = (e - q >= 2 && ieq(q, "id", 2)), isname = (e - q >= 4 && ieq(q, "name", 4));
        q += isid ? 2 : isname ? 4 : 0;
        if (isid || isname) {
            while (q < e && isspace((unsigned char)*q)) q++;
            if (q < e && *q == ':') {
                q++; while (q < e && isspace((unsigned char)*q)) q++;
                const char *t = e; while (t > q && isspace((unsigned char)t[-1])) t--;
                size_t k = (size_t)(t - q); if (k > 255) k = 255;
                if (isid && !have_id) { memcpy(fid, q, k); fid[k] = 0; have_id = 1; }
                if (isname && !have_name) { memcpy(fname, q, k); fname[k] = 0; have_name = 1; }
            }
        }
        p = e + 1;
    }
    char hash[16]; snprintf(hash, sizeof hash, "%08x", tc_crc32_update(0, (const uint8_t *)src, (uint32_t)n));
    char clean[64]; size_t k = 0; int bad = 0;
    for (const char *c = fid; *c && k < sizeof clean - 2; c++) {
        char ch = (char)tolower((unsigned char)*c);
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-') { if (bad) clean[k++] = '-'; bad = 0; clean[k++] = ch; }
        else bad = 1;
    }
    clean[k] = 0;
    size_t lead = strspn(clean, "-"); memmove(clean, clean + lead, k - lead + 1); k -= lead;
    while (k && clean[k - 1] == '-') clean[--k] = 0;
    clip_utf8(clean, 32); k = strlen(clean);
    snprintf(id, idn, k ? "%s" : "my-%s", k ? clean : hash);
    for (char *c = fname; *c; c++) if ((unsigned char)*c < 0x20 || *c == 0x7f) *c = ' ';
    clip_utf8(fname, 64);
    if (fname[0]) snprintf(name, namen, "%s", fname);
    else if (k) snprintf(name, namen, "%s", clean);
    else snprintf(name, namen, "Своя игра %.4s", hash);
}
static void put32(Buf *b, uint32_t v) { uint8_t t[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}; buf_put(b, t, 4); }

static const char *help_records(const char *src, size_t n, Buf *tlv) {
    enum { KEYS = 4 };
    static const char *const key[KEYS] = { "how", "controls", "difficulty", "made-with" };
    static const int bit[KEYS] = { TC_HELP_HOW, TC_HELP_CONTROLS, TC_HELP_DIFF, TC_HELP_MADE }, max[KEYS] = { TC_CART_HOW_MAX, TC_CART_CONTROLS_MAX, TC_CART_DIFF_MAX, TC_CART_MADE_MAX };
    static const uint8_t tag[KEYS] = { TC_CART_TLV_HOW, TC_CART_TLV_CONTROLS, TC_CART_TLV_DIFFICULTY, TC_CART_TLV_MADE_WITH };
    static char why[120];
    tc_help_text t;
    tc_help_from_source(&t, src, (uint32_t)n);
    const char *text[KEYS] = { t.how, t.controls, t.diff, t.made };
    for (int i = 0; i < KEYS; i++) {
        if (t.cut & bit[i]) {
            if (i == 2) snprintf(why, sizeof why, "the `-- difficulty:` line must be 2 to %d names of up to %d bytes each, %d bytes in all", TC_DIFF_NAMES, TC_DIFF_NAME_MAX, TC_CART_DIFF_MAX);
            else snprintf(why, sizeof why, "the `-- %s:` text is too long (the cart takes up to %d bytes)", key[i], max[i]);
            return why;
        }
        size_t l = strlen(text[i]);
        if (!l) continue;
        uint8_t rec[3] = {tag[i], (uint8_t)l, (uint8_t)(l >> 8)};
        buf_put(tlv, rec, 3); buf_put(tlv, text[i], l);
    }
    if (t.cut & TC_HELP_SHELF) { snprintf(why, sizeof why, "the `-- shelf:` name is too long (the cart takes up to %d bytes)", TC_CART_SHELF_MAX); return why; }
    if (t.shelf[0]) {                                                  /* `-- shelf:` is the record 0x06 */
        size_t l = strlen(t.shelf);
        uint8_t rec[3] = {TC_CART_TLV_SHELF, (uint8_t)l, 0};
        buf_put(tlv, rec, 3); buf_put(tlv, t.shelf, l);
    }
    if (t.want_screen[0]) {                                                 /* `-- screen: 400x240` or `-- screen: min 400x240`: the needs record 0x02 (screen only; heap and pool 0; the minimum form has the ninth byte 1) */
        unsigned w = 0, h = 0;
        int min = !strncmp(t.want_screen, "min ", 4);
        sscanf(t.want_screen + (min ? 4 : 0), "%ux%u", &w, &h);
        const uint8_t rec[12] = {TC_CART_TLV_NEEDS, (uint8_t)(8 + min), 0, (uint8_t)w, (uint8_t)(w >> 8), (uint8_t)h, (uint8_t)(h >> 8), 0, 0, 0, 0, 1};
        buf_put(tlv, rec, (size_t)(11 + min));
    }
    if (t.hints[0]) { static const uint8_t rec[4] = {TC_CART_TLV_HINTS, 1, 0, 1}; buf_put(tlv, rec, 4); }   /* `-- hints: yes`: the record 0x0B */
    return NULL;
}

static void make_head(Buf *h, int type, const char *target, int min_engine, int flags, size_t bl, size_t n, uint32_t crc, const char *name, const char *id, const Buf *tlv) {
    size_t nl = strlen(name), tl = strlen(target), il = strlen(id), hl = 24 + 3 + nl + tl + il + tlv->n;
    h->n = 0;
    buf_put(h, "TCRT", 4);
    uint8_t fx[8] = {TC_CART_FORMAT_VERSION, (uint8_t)type, (uint8_t)flags, type == TC_CART_WASM ? TC_CART_XFLAG_COMPILED : 0, (uint8_t)min_engine, (uint8_t)(min_engine >> 8), (uint8_t)hl, (uint8_t)(hl >> 8)};
    buf_put(h, fx, 8); put32(h, (uint32_t)bl); put32(h, (uint32_t)n); put32(h, crc);
    uint8_t l = (uint8_t)nl; buf_put(h, &l, 1); buf_put(h, name, nl);
    l = (uint8_t)tl; buf_put(h, &l, 1); buf_put(h, target, tl);
    l = (uint8_t)il; buf_put(h, &l, 1); buf_put(h, id, il);
    buf_put(h, tlv->p, tlv->n);
}
static int tlv_has_critical(const Buf *tlv) {
    for (size_t i = 0; i + 3 <= tlv->n; i += 3 + ((size_t)tlv->p[i + 1] | (size_t)tlv->p[i + 2] << 8))
        if (tlv->p[i] == TC_CART_TLV_NEEDS || tlv->p[i] == TC_CART_TLV_HINTS) return 1;
    return 0;
}
#define RANGED_AUTO (448u * 1024u)   /* File window of the smallest WASM board. A data cart that is larger than this after deflate is ranged. Same value as in tools/pack.py. */
#define HANDED_MAX (1216u * 1024u)   /* Data window of the smallest WASM board. A longer body cannot be inflated there, so the cart is ranged. Same value as in tools/pack.py. */
static void blocks_body(const uint8_t *raw, size_t rn, Buf *out) {
    enum { LOG2 = TC_BLOCK_LOG2_MAX };
    size_t count = (rn + ((size_t)1 << LOG2) - 1) >> LOG2;
    Buf z = {0};
    uint8_t log2 = LOG2;
    out->n = 0;
    buf_put(out, &log2, 1);
    for (size_t i = 0; i <= count; i++) put32(out, 0);
    for (size_t i = 0; i < count; i++) {
        size_t n = rn - (i << LOG2) < ((size_t)1 << LOG2) ? rn - (i << LOG2) : (size_t)1 << LOG2;
        z.n = 0;
        deflate_raw(raw + (i << LOG2), n, &z);
        uint32_t at = (uint32_t)out->n;
        for (int k = 0; k < 4; k++) out->p[1 + 4 * i + k] = (uint8_t)(at >> (8 * k));
        if (z.n < n) buf_put(out, z.p, z.n); else buf_put(out, raw + (i << LOG2), n);
    }
    uint32_t end = (uint32_t)out->n;
    for (int k = 0; k < 4; k++) out->p[1 + 4 * count + k] = (uint8_t)(end >> (8 * k));
    buf_free(&z);
}
static int32_t mem_reader(void *ctx, uint32_t off, uint8_t *dst, uint32_t n) { memcpy(dst, (const uint8_t *)ctx + off, n); return (int32_t)n; }
static int ranged_check(const tc_cart_info *ci, const uint8_t *file, const uint8_t *raw) {
    uint8_t chunk[4096];
    int e = tc_cart_crc_stream(ci, mem_reader, (void *)file, chunk, sizeof chunk);
    if (!e && (ci->flags & TC_CART_FLAG_DEFLATE)) e = tc_cart_blocks_check(ci->header_len, ci->body_len, ci->raw_len, mem_reader, (void *)file, chunk, sizeof chunk, NULL);
    for (uint32_t at = 0; !e && (ci->flags & TC_CART_FLAG_DEFLATE) && at < ci->raw_len;) {
        tc_block b;
        uint8_t *dst = malloc(((size_t)1 << TC_BLOCK_LOG2_MAX));
        tc_inflate_res r;
        if ((e = tc_cart_block_at(ci->header_len, ci->body_len, ci->raw_len, mem_reader, (void *)file, at, &b))) { free(dst); break; }
        if (b.stored_len == b.raw_len) memcpy(dst, file + ci->header_len + b.off, b.raw_len);
        else if (tc_inflate(file + ci->header_len + b.off, b.stored_len, dst, b.raw_len, &r) || r.out_len != b.raw_len || r.in_used != b.stored_len) e = TC_CART_INFLATE;
        if (!e && memcmp(dst, raw + b.raw_off, b.raw_len)) e = TC_CART_CRC;
        free(dst);
        at = b.raw_off + b.raw_len;
    }
    return e;
}
static int cart_finish(int type, const char *target, int min_engine, int xflags_blobs, const uint8_t *raw, size_t rn, const char *name, const char *id, const Buf *tlv, Buf *out, char *err, size_t errn) {
    Buf body = {0}, head = {0}, blocks = {0};
    deflate_raw(raw, rn, &body);
    int deflated = body.n < rn, flags = (deflated ? 1 : 0) | xflags_blobs | (tlv_has_critical(tlv) ? TC_CART_FLAG_CRITICAL_TLV : 0), ranged = 0;
    const uint8_t *bp = deflated ? body.p : raw; size_t bl = deflated ? body.n : rn;
    if (type == TC_CART_DATA && !xflags_blobs && (rn > HANDED_MAX || 24 + 3 + strlen(name) + strlen(target) + strlen(id) + tlv->n + bl > RANGED_AUTO)) {
        ranged = 1;
        blocks_body(raw, rn, &blocks);
        flags = (flags & ~TC_CART_FLAG_DEFLATE) | TC_CART_FLAG_RANGED;
        bp = raw; bl = rn;
        if (blocks.n < rn) { flags |= TC_CART_FLAG_DEFLATE; bp = blocks.p; bl = blocks.n; }
    }
    make_head(&head, type, target, min_engine, flags, bl, rn, 0, name, id, tlv);
    uint32_t crc = tc_crc32_update(tc_crc32_update(0, head.p, (uint32_t)head.n), ranged ? bp : raw, (uint32_t)(ranged ? bl : rn));
    make_head(&head, type, target, min_engine, flags, bl, rn, crc, name, id, tlv);
    out->n = 0; buf_put(out, head.p, head.n); buf_put(out, bp, bl);
    tc_cart_info ci; uint8_t *chk = ranged ? NULL : malloc(rn + 1);
    int e = tc_cart_parse(out->p, (uint32_t)out->n, &ci);
    if (!e && ranged) e = ranged_check(&ci, out->p, raw);
    else if (!e) {
        e = chk ? tc_cart_body(&ci, chk, (uint32_t)rn) : TC_CART_NO_ROOM;
        if (!e && memcmp(chk, raw, rn)) e = TC_CART_CRC;
    }
    if (e) snprintf(err, errn, "the packed cart does not read back: %s", tc_cart_err_name(e));
    buf_free(&body); buf_free(&head); buf_free(&blocks); free(chk);
    return e;
}
/* blobs is NULL for a plain Lua cart. Otherwise blobs is a body with src as its code (docs/cart.md "Blobs"), and the cart gets flag 2. */
int cart_build(const char *src, size_t n, const Buf *blobs, const char *id, const char *name, const Buf *cover, int min_engine, Buf *out, char *err, size_t errn) {
    Buf tlv = {0};
    const uint8_t *raw = blobs ? blobs->p : (const uint8_t *)src; size_t rn = blobs ? blobs->n : n;
    const char *bad = help_records(src, n, &tlv);
    if (bad) { snprintf(err, errn, "%s", bad); buf_free(&tlv); return 1; }
    if (cover) buf_put(&tlv, cover->p, cover->n);
    Program prog = {0};
    prog.src = src; prog.len = n;
    if (blobs) program_blobs_text(&prog, blobs->p, blobs->n, "");
    int need = program_min_engine(&prog);
    if (need > min_engine) min_engine = need;
    if (min_engine < 1) min_engine = 1;
    int e = cart_finish(2, "", min_engine, blobs ? 2 : 0, raw, rn, name, id, &tlv, out, err, errn);
    buf_free(&tlv);
    return e;
}
int cart_build_wasm(const Buf *wasm, const Buf *meta, const char *id, const char *name, const Buf *cover, int min_engine, Buf *out, char *err, size_t errn) {
    Buf tlv = {0};
    const char *bad = help_records((const char *)meta->p, meta->n, &tlv);
    if (bad) { snprintf(err, errn, "%s", bad); buf_free(&tlv); return 1; }
    if (cover) buf_put(&tlv, cover->p, cover->n);
    int need = engine_need_wasm(wasm->p, wasm->n);
    if (need > min_engine) min_engine = need;
    int e = cart_finish(TC_CART_WASM, "", min_engine < 1 ? 1 : min_engine, 0, wasm->p, wasm->n, name, id, &tlv, out, err, errn);
    buf_free(&tlv);
    return e;
}
int cart_build_file(const uint8_t *file, size_t n, const char *target, const char *name, const char *ext, const Buf *cover, Buf *out, char *err, size_t errn) {
    Buf tlv = {0};
    uint8_t rec[3] = {TC_CART_TLV_FILE, (uint8_t)strlen(ext), 0};
    buf_put(&tlv, rec, 3); buf_put(&tlv, ext, strlen(ext));
    if (cover) buf_put(&tlv, cover->p, cover->n);
    int e = cart_finish(3, target, 1, 0, file, n, name, "", &tlv, out, err, errn);
    buf_free(&tlv);
    return e;
}
void base64url(const uint8_t *d, size_t n, Buf *out) {
    static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    for (size_t i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)d[i] << 16 | (i + 1 < n ? (uint32_t)d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        char c[4] = {T[v >> 18 & 63], T[v >> 12 & 63], T[v >> 6 & 63], T[v & 63]};
        buf_put(out, c, i + 2 < n ? 4 : i + 1 < n ? 3 : 2);
    }
}
/* base32768 (qntm), 15 bits per character. Same character set as web/b32768.js. */
static const uint16_t LONG_R[] = {0x04A0,0x04BF,0x0500,0x051F,0x0680,0x06BF,0x0760,0x079F,0x07C0,0x07DF,0x1000,0x101F,0x10A0,0x10BF,0x1100,0x115F,0x1180,0x119F,0x11E0,0x123F,0x1260,0x127F,0x12E0,0x12FF,0x1320,0x133F,0x13A0,0x13DF,0x1420,0x165F,0x16A0,0x16DF,0x1780,0x179F,0x1820,0x185F,0x18C0,0x18DF,0x1980,0x199F,0x19E0,0x19FF,0x1A20,0x1A3F,0x1BC0,0x1BDF,0x1C00,0x1C1F,0x1D00,0x1D1F,0x21E0,0x21FF,0x22C0,0x22DF,0x2340,0x23DF,0x2400,0x241F,0x2500,0x275F,0x2780,0x27BF,0x2800,0x297F,0x29A0,0x29BF,0x2A20,0x2A5F,0x2A80,0x2ABF,0x2AE0,0x2B5F,0x2C00,0x2C1F,0x2C80,0x2CDF,0x2D00,0x2D1F,0x2D40,0x2D5F,0x2EA0,0x2EDF,0x31C0,0x31DF,0x3400,0x4D9F,0x4DC0,0x9FBF,0xA000,0xA47F,0xA4A0,0xA4BF,0xA500,0xA5FF,0xA640,0xA65F,0xA6A0,0xA6DF,0xA700,0xA75F,0xA780,0xA79F,0xA840,0xA85F};
static const uint16_t SHORT_R[] = {0x0180,0x019F,0x0240,0x029F};
static uint16_t nth(const uint16_t *r, size_t nr, uint32_t z) {
    for (size_t i = 0; i < nr; i += 2) { uint32_t len = (uint32_t)(r[i + 1] - r[i]) + 1; if (z < len) return (uint16_t)(r[i] + z); z -= len; }
    return 0;
}
static void put_utf8(Buf *o, uint32_t c) {
    uint8_t t[3]; size_t k;
    if (c < 0x80) { t[0] = (uint8_t)c; k = 1; }
    else if (c < 0x800) { t[0] = (uint8_t)(0xC0 | c >> 6); t[1] = (uint8_t)(0x80 | (c & 63)); k = 2; }
    else { t[0] = (uint8_t)(0xE0 | c >> 12); t[1] = (uint8_t)(0x80 | (c >> 6 & 63)); t[2] = (uint8_t)(0x80 | (c & 63)); k = 3; }
    buf_put(o, t, k);
}
void base32768(const uint8_t *d, size_t n, Buf *out) {
    uint32_t z = 0; int nb = 0;
    for (size_t i = 0; i < n; i++)
        for (int j = 7; j >= 0; j--) {
            z = (z << 1) | ((d[i] >> j) & 1);
            if (++nb == 15) { put_utf8(out, nth(LONG_R, sizeof LONG_R / 2, z)); z = 0; nb = 0; }
        }
    if (nb) {
        while (nb != 15 && nb != 7) { z = (z << 1) | 1; nb++; }
        put_utf8(out, nb == 15 ? nth(LONG_R, sizeof LONG_R / 2, z) : nth(SHORT_R, sizeof SHORT_R / 2, z));
    }
}
