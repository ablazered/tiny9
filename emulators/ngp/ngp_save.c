/* Save data: header (magic, game, length), then number and packed bytes of each changed 8 KB sector. Erased sector: number + 0x8000, no bytes. */
#include "ngp_prog.h"
#include "plat.h"

enum { AREA = 65536, HEAD = 12, QUIET = 30, STEP = 4 };
static uint8_t area[AREA];
static uint32_t game, size, at, end;
static int quiet, next;

static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> i * 8); }
static uint32_t get32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
/* Control byte c: for 0..127, c + 1 literal bytes follow. For 128..255, the next byte repeats c - 125 times. */
static uint32_t pack(const uint8_t *s, uint8_t *o, uint32_t room) {
    uint32_t n = 0;
    for (int i = 0; i < NG_SECTOR;) {
        int run = 1;
        while (i + run < NG_SECTOR && run < 130 && s[i + run] == s[i]) run++;
        if (run >= 3) { if (n + 2 > room) return 0; o[n++] = (uint8_t)(run + 125); o[n++] = s[i]; i += run; continue; }
        int k = 1;
        while (i + k < NG_SECTOR && k < 128 && !(i + k + 2 < NG_SECTOR && s[i + k] == s[i + k + 1] && s[i + k] == s[i + k + 2])) k++;
        if (n + 1 + (uint32_t)k > room) return 0;
        o[n++] = (uint8_t)(k - 1);
        while (k--) o[n++] = s[i++];
    }
    return n;
}
static uint32_t unpack(const uint8_t *s, uint32_t len, uint8_t *o) {
    uint32_t at = 0;
    for (int i = 0; i < NG_SECTOR;) {
        if (at + 2 > len) return 0;
        const int c = s[at++], n = c < 128 ? c + 1 : c - 125;
        if (i + n > NG_SECTOR || (c < 128 && at + (uint32_t)n > len)) return 0;
        for (int k = 0; k < n; k++) o[i++] = c < 128 ? s[at++] : s[at];
        if (c >= 128) at++;
    }
    return at;
}
void save_open(uint32_t id) {
    game = id; quiet = 0; next = -1; size = AREA; at = end = HEAD;
    while (size && p_save_get((int)size - 1, area, 1)) size /= 2;
    if (!size || p_save_get(0, area, (int)size) || get32(area) != 0x3150474Eu || get32(area + 4) != id || get32(area + 8) > size - HEAD) return;
    end = HEAD + get32(area + 8);
}
int save_restore(void) {
    static uint32_t sector[NG_SECTOR / 4];
    for (int i = 0; i < STEP; i++) {
        if (at + 2 > end) { flash_dirty = 0; return 1; }
        const int code = area[at] | area[at + 1] << 8, n = code & 0x7FFF;
        at += 2;
        if (!flash_has(n)) { at = end; continue; }
        if (code & 0x8000) { flash_restore(n, 0); continue; }
        const uint32_t k = unpack(area + at, end - at, (uint8_t *)sector);
        if (!k) { at = end; continue; }
        flash_restore(n, (const uint8_t *)sector);
        at += k;
    }
    return 0;
}
void save_flush(void) {
    if (flash_dirty) { flash_dirty = 0; quiet = 1; next = -1; return; }
    if (next < 0) {
        if (!quiet || ++quiet < QUIET) return;
        quiet = 0; next = 0; at = HEAD;
    }
    for (int done = 0; next < NG_ROM_MAX / NG_SECTOR; next++) {
        if (!flash_changed[next] || !flash_has(next)) continue;
        if (done++ == STEP) return;
        const uint32_t *w = (const uint32_t *)(const void *)flash_sector(next);
        int full = 0;
        while (full < NG_SECTOR / 4 && w[full] == ~0u) full++;
        const int empty = full == NG_SECTOR / 4;
        const uint32_t k = at + 2 > size || empty ? 0 : pack((const uint8_t *)w, area + at + 2, size - at - 2);
        if (at + 2 > size || (!k && !empty)) { next = -1; return; }
        area[at] = (uint8_t)next; area[at + 1] = (uint8_t)(next >> 8 | (empty ? 0x80 : 0));
        at += 2 + k;
    }
    next = -1;
    put32(area, 0x3150474Eu); put32(area + 4, game); put32(area + 8, at - HEAD);
    for (uint32_t i = 0; i < at; i += 4096) p_save_put((int)i, area + i, (int)(at - i < 4096 ? at - i : 4096));
}
