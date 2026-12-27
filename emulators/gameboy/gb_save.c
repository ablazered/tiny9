/* Game Boy battery saves: a header with four entries and four slots (one 32 KB, three 8 KB). Only the first 32 KB of a 128 KB RAM are saved. */
#include "gb_core.h"
#include "gb_save.h"
#include "plat.h"

enum { ENTRIES = 4, ENT = 16, HEAD = 64, SLOT0 = 0x100, BIG = 0x8000, SMALL = 0x2000 };
static int slot_off(int e) { return e == 0 ? SLOT0 : SLOT0 + BIG + (e - 1) * SMALL; }
static uint32_t crc, saved_hash;
static int entry = -1, enabled;
static uint8_t *ram;
static uint32_t ram_len;
static uint8_t head[HEAD];

static uint32_t crc32(const uint8_t *p, uint32_t n, uint32_t c) {
    for (uint32_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (uint32_t)-(int32_t)(c & 1)); }
    return c;
}
static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static int has_battery(uint8_t type) { return type == 0x03 || type == 0x06 || type == 0x09 || type == 0x0D || type == 0x0F || type == 0x10 || type == 0x13 || type == 0x1B || type == 0x1E; }
static uint32_t fnv(const uint8_t *p, uint32_t n) { uint32_t h = 2166136261u; for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u; return h; }
void gs_open(const uint8_t *rom, uint32_t rom_len) {
    entry = -1; enabled = 0;
    ram = gbc_sram(&ram_len);
    if (!has_battery(rom[0x147]) || !ram_len) return;
    crc = crc32(rom + 0x100, 0x50, 0xFFFFFFFFu) ^ rom_len;
    if (p_save_get(0, head, HEAD)) return;
    if (get32(head) != 0x31534247u) p_zero(head, HEAD);
    put32(head, 0x31534247u);
    int big = ram_len > SMALL, lo = big ? 0 : 1, hi = big ? 1 : ENTRIES, best = lo;
    uint32_t newest = 0;
    for (int e = 0; e < ENTRIES; e++) if (get32(head + 4 + e * ENT + 4) > newest) newest = get32(head + 4 + e * ENT + 4);
    for (int e = lo; e < hi; e++) {
        uint8_t *h = head + 4 + e * ENT;
        if (get32(h) == crc && get32(h + 4)) { best = e; break; }
        if (get32(h + 4) < get32(head + 4 + best * ENT + 4)) best = e;
    }
    uint8_t *h = head + 4 + best * ENT;
    if (get32(h) == crc && get32(h + 4)) {
        p_save_get(slot_off(best), ram, (int)ram_len);
        if (gbc_rtc()) for (int i = 0; i < 5; i++) gbc_rtc()[i] = h[8 + i];
    } else put32(h, crc);
    put32(h + 4, newest + 1);
    entry = best; enabled = 1;
    saved_hash = fnv(ram, ram_len);                   /* The entry is stored at the first RAM change, so a game that never writes its RAM causes no flash write. */
}
void gs_flush(void) {
    if (!enabled || !gbc_dirty()) return;
    uint32_t h = fnv(ram, ram_len);
    if (h == saved_hash) return;
    saved_hash = h;
    uint8_t *e = head + 4 + entry * ENT;
    if (gbc_rtc()) for (int i = 0; i < 5; i++) e[8 + i] = gbc_rtc()[i];
    p_save_put(0, head, HEAD);
    p_save_put(slot_off(entry), ram, (int)ram_len);
}
