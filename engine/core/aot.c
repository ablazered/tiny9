#include <string.h>
#include "aot.h"
#include "store.h"

static struct {
    tc_cart_aot rec;
    const uint8_t *file;                 /* Cart in memory. NULL: the part is read from the store under key. */
    char key[TC_STORE_KEY_MAX + 1];
    uint32_t part_at;
    int staged;
    uint8_t *work;                       /* Set by tc_aot_open: raw bytes of the cached block, then space for stored bytes. */
    uint32_t cached_off, cached_len;
} st;

void tc_aot_stage(const tc_cart_info *ci, const char *key) {
    st.staged = 0;
    st.work = NULL;
    st.cached_len = 0;
    if (!ci || !ci->aot.part_len || (!ci->part && !key)) return;
    st.rec = ci->aot;
    st.file = ci->part ? ci->header : NULL;
    if (!st.file && strlen(key) > TC_STORE_KEY_MAX) return;
    if (!st.file) strcpy(st.key, key);
    st.part_at = ci->header_len + ci->body_len;
    st.staged = 1;
}

const tc_cart_aot *tc_aot_staged(void) { return st.staged ? &st.rec : NULL; }

static int32_t file_read(void *ctx, uint32_t off, uint8_t *dst, uint32_t n) {
    (void)ctx;
    if (st.file) { memcpy(dst, st.file + off, n); return (int32_t)n; }
    return tc_host_store_read_at(st.key, off, dst, n);
}

int tc_aot_open(uint8_t *work) {
    st.work = NULL;
    st.cached_len = 0;
    if (!st.staged) return TC_AOT_BAD;
    tc_cart_info ci = { .header_len = 0, .body_len = st.part_at, .aot = st.rec };     /* tc_cart_aot_check reads the part at header_len + body_len */
    if (tc_cart_aot_check(&ci, file_read, NULL, work, TC_AOT_WORK)) return TC_AOT_BAD;
    st.work = work;
    return TC_AOT_OK;
}

static int load_block(uint32_t pos) {
    tc_block b;
    uint8_t *raw = st.work, *stored = st.work + (TC_AOT_WORK >> 1);
    st.cached_len = 0;
    if (tc_cart_block_at(st.part_at, st.rec.part_len, st.rec.elf_len, file_read, NULL, pos, &b)) return TC_AOT_BAD;
    if (b.stored_len == b.raw_len) {
        if (file_read(NULL, st.part_at + b.off, raw, b.raw_len) != (int32_t)b.raw_len) return TC_AOT_BAD;
    } else {
        tc_inflate_res r;
        if (file_read(NULL, st.part_at + b.off, stored, b.stored_len) != (int32_t)b.stored_len) return TC_AOT_BAD;
        if (tc_inflate(stored, b.stored_len, raw, b.raw_len, &r) || r.out_len != b.raw_len || r.in_used != b.stored_len) return TC_AOT_BAD;
    }
    st.cached_off = b.raw_off;
    st.cached_len = b.raw_len;
    return TC_AOT_OK;
}

int tc_aot_read(uint32_t off, uint8_t *dst, uint32_t n) {
    if (!st.work || off > st.rec.elf_len || n > st.rec.elf_len - off) return TC_AOT_BAD;
    while (n) {
        if (!st.cached_len || off < st.cached_off || off >= st.cached_off + st.cached_len) { if (load_block(off)) return TC_AOT_BAD; }
        uint32_t at = off - st.cached_off, k = st.cached_len - at < n ? st.cached_len - at : n;
        memcpy(dst, st.work + at, k);
        dst += k; off += k; n -= k;
    }
    return TC_AOT_OK;
}
