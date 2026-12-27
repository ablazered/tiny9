/* Battery saves: 7 slots of 8 KB and a header of 7 entries (CRC-32 of PRG and CHR, use stamp). A new game replaces the least recently used slot. */
#include "nes_core.h"
#include "nes_save.h"
#include "../common/plat.h"

enum { ENTRIES = 7, ENT = 8, HEAD = 4 + ENTRIES * ENT, SLOT0 = 0x100, MAGIC = 0x3153454Eu };
static uint32_t saved_hash;
static int entry = -1;
static uint8_t *ram;
static uint32_t ram_len;
static uint8_t head[HEAD];

static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t fnv(const uint8_t *p, uint32_t n) { uint32_t h = 2166136261u; for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u; return h; }
static int slot_off(int e) { return SLOT0 + e * NC_SRAM; }
void nsv_open(void) {
    entry = -1;
    ram = nc_sram(&ram_len);
    if (!ram_len || p_save_get(0, head, HEAD)) return;
    if (get32(head) != MAGIC) p_zero(head, HEAD);
    put32(head, MAGIC);
    const uint32_t id = nc_id();
    uint32_t newest = 0;
    int best = 0;
    for (int e = 0; e < ENTRIES; e++) if (get32(head + 4 + e * ENT + 4) > newest) newest = get32(head + 4 + e * ENT + 4);
    for (int e = 0; e < ENTRIES; e++) {
        const uint8_t *h = head + 4 + e * ENT;
        if (get32(h) == id && get32(h + 4)) { best = e; break; }
        if (get32(h + 4) < get32(head + 4 + best * ENT + 4)) best = e;
    }
    uint8_t *h = head + 4 + best * ENT;
    if (get32(h) == id && get32(h + 4)) p_save_get(slot_off(best), ram, (int)ram_len);
    else put32(h, id);
    put32(h + 4, newest + 1);
    entry = best;
    saved_hash = fnv(ram, ram_len);        /* A game that never writes its RAM causes no flash write. */
}
void nsv_flush(void) {
    if (entry < 0 || !nc_dirty()) return;
    const uint32_t h = fnv(ram, ram_len);
    if (h == saved_hash) return;
    saved_hash = h;
    p_save_put(0, head, HEAD);
    p_save_put(slot_off(entry), ram, (int)ram_len);
}
