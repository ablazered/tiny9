/* The head sector holds the header and then payload. Other sectors start with TAIL, so payload cannot pass as a header. */
#include <string.h>
#include "slots.h"

#define MAGIC 0x32533954u
#define TAIL 0x54533954u
#define TAIL_HDR 4u
enum { TRIM_READS = 8 };         /* Maximum number of sectors that one trim step checks, to keep the wait for the store short. */
typedef struct { uint32_t magic, seq, len, pcrc; char key[T9_KEY_MAX + 1]; uint16_t tail[T9_SLOT_TAILS]; uint32_t reserved[3], hcrc; } hdr;
_Static_assert(sizeof(hdr) == T9_SLOT_HDR, "header size");

uint32_t t9_crc32(uint32_t crc, const void *p, size_t n) {
    static const uint32_t T[16] = { 0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C,
                                    0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C, 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C };
    const uint8_t *b = p;
    crc = ~crc;
    while (n--) { crc ^= *b++; crc = (crc >> 4) ^ T[crc & 15]; crc = (crc >> 4) ^ T[crc & 15]; }
    return ~crc;
}

static uint32_t hcrc(const hdr *h) { return t9_crc32(0, h, offsetof(hdr, hcrc)); }
static uint32_t key_hash(const char *key) { return t9_crc32(0, key, strlen(key)); }
static uint32_t sectors_of(const t9_slots *s, uint32_t len) {
    const uint32_t first = s->fl.sector - T9_SLOT_HDR, more = s->fl.sector - TAIL_HDR;
    return len <= first ? 1 : 1 + (len - first + more - 1) / more;
}
static int is_record(const t9_sector *t) { return t->state == T9_SEC_HEAD || t->state == T9_SEC_OLD; }

static uint32_t piece(const t9_slots *s, const hdr *h, uint32_t i, uint32_t k, uint32_t *off, uint32_t *at) {
    const uint32_t first = s->fl.sector - T9_SLOT_HDR, more = s->fl.sector - TAIL_HDR;
    *at = k ? first + (k - 1) * more : 0;
    *off = k ? h->tail[k - 1] * s->fl.sector + TAIL_HDR : i * s->fl.sector + T9_SLOT_HDR;
    const uint32_t cap = k ? more : first, left = h->len - *at;
    return left < cap ? left : cap;
}

static int read_head(t9_slots *s, uint32_t i, hdr *h) {
    if (s->fl.read(s->fl.ctx, i * s->fl.sector, h, sizeof *h) || h->magic != MAGIC || h->hcrc != hcrc(h) || h->key[T9_KEY_MAX]) return -1;
    if (h->len > s->fl.size || sectors_of(s, h->len) > 1 + T9_SLOT_TAILS) return -1;
    for (uint32_t k = 0; k + 1 < sectors_of(s, h->len); k++) {
        if (h->tail[k] >= s->nsec || h->tail[k] == i) return -1;
        for (uint32_t j = 0; j < k; j++) if (h->tail[j] == h->tail[k]) return -1;
    }
    return 0;
}

static int payload_ok(t9_slots *s, const hdr *h, uint32_t i) {
    uint8_t buf[256];
    uint32_t c = 0;
    for (uint32_t k = 0; k < sectors_of(s, h->len); k++) {
        uint32_t off, at, n = piece(s, h, i, k, &off, &at), w;
        if (k && (s->fl.read(s->fl.ctx, off - TAIL_HDR, &w, sizeof w) || w != TAIL)) return 0;
        while (n) {
            const uint32_t m = n < sizeof buf ? n : (uint32_t)sizeof buf;
            if (s->fl.read(s->fl.ctx, off, buf, m)) return 0;
            c = t9_crc32(c, buf, m);
            off += m; n -= m;
        }
    }
    return c == h->pcrc;
}

static void drop(t9_slots *s, uint32_t i) {
    for (uint32_t k = 0; k < s->nsec; k++) if (s->sec[k].state == T9_SEC_TAIL && s->sec[k].head == i) s->sec[k].state = T9_SEC_FREE;
    s->sec[i].state = T9_SEC_FREE;
}
/* Writing 0 to the first word needs no erase and invalidates the header CRC, even if the write is interrupted. */
static int retire(t9_slots *s, uint32_t i) {
    static const uint32_t zero;
    if (s->fl.write(s->fl.ctx, i * s->fl.sector, &zero, sizeof zero)) return -1;
    drop(s, i);
    return 0;
}

static void enter(t9_slots *s, uint32_t i, const hdr *h) {
    const uint32_t n = sectors_of(s, h->len);
    s->sec[i] = (t9_sector){ .seq = h->seq, .len = h->len, .khash = key_hash(h->key), .head = (uint16_t)i, .state = T9_SEC_HEAD, .n = (uint8_t)n };
    for (uint32_t k = 0; k + 1 < n; k++) s->sec[h->tail[k]] = (t9_sector){ .head = (uint16_t)i, .state = T9_SEC_TAIL };
}

static int key_is(t9_slots *s, uint32_t i, const char *key, uint32_t khash) {
    char k[T9_KEY_MAX + 1];
    return s->sec[i].khash == khash && !s->fl.read(s->fl.ctx, i * s->fl.sector + offsetof(hdr, key), k, sizeof k) && !strncmp(k, key, sizeof k);
}
static int newest(t9_slots *s, const char *key) {
    const uint32_t kh = key_hash(key);
    int best = -1;
    for (uint32_t i = 0; i < s->nsec; i++)
        if (is_record(&s->sec[i]) && (best < 0 || s->sec[i].seq > s->sec[best].seq) && key_is(s, i, key, kh)) best = (int)i;
    return best;
}

int t9_slots_open(t9_slots *s, const t9_flash *fl, t9_sector *tab, uint32_t nt) {
    memset(s, 0, sizeof *s);
    s->fl = *fl;
    s->sec = tab;
    s->nsec = fl->sector ? fl->size / fl->sector : 0;
    if (s->nsec > nt) s->nsec = nt;
    memset(tab, 0, nt * sizeof *tab);
    if (s->nsec < 2 || fl->sector <= T9_SLOT_HDR) return -1;
    hdr h;
    for (uint32_t i = 0; i < s->nsec; i++) {
        if (read_head(s, i, &h) || !payload_ok(s, &h, i)) continue;
        int lost = 0;
        for (uint32_t k = 0; k + 1 < sectors_of(s, h.len); k++) {
            const t9_sector *t = &s->sec[h.tail[k]];
            if (t->state == T9_SEC_TAIL && s->sec[t->head].seq > h.seq) lost = 1;
        }
        if (lost) continue;
        for (uint32_t k = 0; k + 1 < sectors_of(s, h.len); k++) if (s->sec[h.tail[k]].state == T9_SEC_TAIL) drop(s, s->sec[h.tail[k]].head);
        enter(s, i, &h);
        if (h.seq > s->seq) { s->seq = h.seq; s->next = (i + 1) % s->nsec; }
    }
    for (uint32_t i = 0; i < s->nsec; i++) {
        char key[T9_KEY_MAX + 1];
        if (!is_record(&s->sec[i]) || s->fl.read(s->fl.ctx, i * s->fl.sector + offsetof(hdr, key), key, sizeof key)) continue;
        if (newest(s, key) != (int)i) s->sec[i].state = T9_SEC_OLD;
    }
    return 0;
}

int32_t t9_slots_read(t9_slots *s, const char *key, void *dst, uint32_t cap) {
    for (int i; (i = newest(s, key)) >= 0; drop(s, (uint32_t)i)) {
        s->sec[i].state = T9_SEC_HEAD;
        hdr h;
        if (read_head(s, (uint32_t)i, &h) || !payload_ok(s, &h, (uint32_t)i)) continue;
        int bad = 0;
        for (uint32_t k = 0; k < sectors_of(s, h.len) && !bad; k++) {
            uint32_t off, at, n = piece(s, &h, (uint32_t)i, k, &off, &at);
            if (at >= cap) break;
            if (n > cap - at) n = cap - at;
            bad = n && s->fl.read(s->fl.ctx, off, (uint8_t *)dst + at, n);
        }
        if (!bad) return (int32_t)h.len;
    }
    return -1;
}

static int is_blank(t9_slots *s, uint32_t i) {
    uint32_t buf[64];
    for (uint32_t o = 0; o < s->fl.sector; o += sizeof buf) {
        if (s->fl.read(s->fl.ctx, i * s->fl.sector + o, buf, sizeof buf)) return -1;
        for (uint32_t k = 0; k < sizeof buf / sizeof buf[0]; k++) if (buf[k] != 0xFFFFFFFFu) return 0;
    }
    return 1;
}
static int erase_sector(t9_slots *s, uint32_t i) {
    const int blank = is_blank(s, i);
    return blank < 0 ? -1 : blank ? 0 : s->fl.erase(s->fl.ctx, i * s->fl.sector, s->fl.sector);
}

static int take_sector(t9_slots *s) {
    for (;;) {
        for (uint32_t k = 0; k < s->nsec; k++) {
            const uint32_t i = (s->next + k) % s->nsec;
            if (s->sec[i].state == T9_SEC_FREE || s->sec[i].state == T9_SEC_BLANK) { s->next = (i + 1) % s->nsec; return (int)i; }
        }
        int old = -1;
        for (uint32_t i = 0; i < s->nsec; i++) if (s->sec[i].state == T9_SEC_OLD && (old < 0 || s->sec[i].seq < s->sec[old].seq)) old = (int)i;
        if (old < 0 || retire(s, (uint32_t)old)) return -1;
    }
}

static int give_back(t9_slots *s) {
    for (uint32_t i = 0; i < s->nsec; i++) if (s->sec[i].state == T9_SEC_TAIL && s->sec[i].head == UINT16_MAX) s->sec[i].state = T9_SEC_FREE;
    return -1;
}

int t9_slots_write(t9_slots *s, const char *key, const void *src, uint32_t len) {
    if (strlen(key) > T9_KEY_MAX || len > s->fl.size || sectors_of(s, len) > 1 + T9_SLOT_TAILS) return -1;
    const uint32_t need = sectors_of(s, len);
    const int prev = newest(s, key);
    uint32_t others = 0, largest = need, own = prev < 0 ? 0 : s->sec[prev].n;
    for (uint32_t i = 0; i < s->nsec; i++) {
        if (s->sec[i].state != T9_SEC_HEAD || (int)i == prev) continue;
        others += s->sec[i].n;
        if (s->sec[i].n > largest) largest = s->sec[i].n;
    }
    if (others + own + need > s->nsec || (need > own && others + need + largest > s->nsec)) return T9_SLOTS_FULL;      /* The second condition keeps room for a second copy of the largest record after this write. */

    uint16_t at[1 + T9_SLOT_TAILS];
    for (uint32_t k = 0; k < need; k++) {
        const int i = take_sector(s);
        if (i < 0) return give_back(s);
        const int blank = s->sec[i].state == T9_SEC_BLANK;
        s->sec[i].state = T9_SEC_TAIL;
        s->sec[i].head = UINT16_MAX;
        at[k] = (uint16_t)i;
        if (!blank && erase_sector(s, (uint32_t)i)) return give_back(s);
    }
    hdr h;
    memset(&h, 0, sizeof h);
    h.magic = MAGIC; h.seq = s->seq + 1; h.len = len; h.pcrc = t9_crc32(0, src, len);
    strcpy(h.key, key);
    for (uint32_t k = 1; k < need; k++) h.tail[k - 1] = at[k];
    h.hcrc = hcrc(&h);
    s->seq = h.seq;                                                      /* The sequence number advances even if the write fails, so no two headers on the flash have the same number. */
    for (uint32_t k = need; k-- > 0;) {
        static const uint32_t word = TAIL;
        uint32_t off, from, n = piece(s, &h, at[0], k, &off, &from);
        if ((k && s->fl.write(s->fl.ctx, off - TAIL_HDR, &word, sizeof word)) || (n && s->fl.write(s->fl.ctx, off, (const uint8_t *)src + from, n))) return give_back(s);
    }
    if (s->fl.write(s->fl.ctx, at[0] * s->fl.sector, &h, sizeof h)) return give_back(s);      /* The header is written last, so a valid header means that the payload is complete. */
    if (prev >= 0) s->sec[prev].state = T9_SEC_OLD;
    enter(s, at[0], &h);
    return 0;
}

int t9_slots_delete(t9_slots *s, const char *key) {
    const uint32_t kh = key_hash(key);
    const int last = newest(s, key);
    for (uint32_t i = 0; i < s->nsec; i++)
        if ((int)i != last && is_record(&s->sec[i]) && key_is(s, i, key, kh) && retire(s, i)) return -1;
    return last < 0 ? 0 : retire(s, (uint32_t)last);
}

void t9_slots_each(t9_slots *s, void (*fn)(void *ctx, const char *key, uint32_t bytes), void *ctx) {
    for (uint32_t i = 0; i < s->nsec; i++) {
        char key[T9_KEY_MAX + 1];
        if (s->sec[i].state == T9_SEC_HEAD && !s->fl.read(s->fl.ctx, i * s->fl.sector + offsetof(hdr, key), key, sizeof key)) { key[T9_KEY_MAX] = 0; fn(ctx, key, s->sec[i].n * s->fl.sector); }
    }
}

int t9_slots_trim_step(t9_slots *s) {
    int reads = 0;
    for (uint32_t i = 0; i < s->nsec; i++) {
        t9_sector *t = &s->sec[i];
        if (t->state != T9_SEC_FREE && t->state != T9_SEC_OLD) continue;
        if (reads++ == TRIM_READS) return 1;
        const int blank = is_blank(s, i);
        if (blank < 0) return 0;
        if (t->state == T9_SEC_OLD) drop(s, i);
        if (!blank && s->fl.erase(s->fl.ctx, i * s->fl.sector, s->fl.sector)) return 0;
        t->state = T9_SEC_BLANK;
        if (!blank) return 1;
    }
    return 0;
}
