/* Battery RAM in the program's save area: an 8-byte header (magic, CRC-32 of the ROM), then 32 KB of RAM. One slot per game. */
#include "plat.h"
#include "sega.h"
#include "sega_save.h"

enum { HEAD = 8, BLOCK = 1024, BLOCKS = SG_SRAM / BLOCK };
static uint32_t sum[BLOCKS];
static uint8_t head[HEAD];
static int usable, kept;

static uint32_t fnv(const uint8_t *p) { uint32_t h = 2166136261u; for (int i = 0; i < BLOCK; i += 4) h = (((h ^ p[i]) * 16777619u ^ p[i + 1]) * 16777619u ^ p[i + 2]) * 16777619u ^ p[i + 3]; return h * 16777619u; }
static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> i * 8); }
void sv_open(void) {
    uint32_t n;
    uint8_t *ram = sg_sram(&n), was[HEAD];
    put32(head, 0x31474553u ); put32(head + 4, sg_id());
    usable = p_save_get(HEAD + SG_SRAM - 1, was, 1) == 0 && p_save_get(0, was, HEAD) == 0;
    kept = usable;
    for (int i = 0; i < HEAD; i++) kept &= was[i] == head[i];
    if (kept) p_save_get(HEAD, ram, SG_SRAM);
    for (int b = 0; b < BLOCKS; b++) sum[b] = fnv(ram + b * BLOCK);
}
void sv_flush(void) {
    uint32_t n;
    const uint8_t *ram = sg_sram(&n);
    if (!usable || !n || !sg_sram_dirty()) return;
    for (int b = 0; b < BLOCKS; b++) {
        const uint32_t h = fnv(ram + b * BLOCK);
        if (kept && h == sum[b]) continue;       /* Without a matching header, write every block: the save area may hold another game's RAM. */
        sum[b] = h;
        p_save_put(HEAD + b * BLOCK, ram + b * BLOCK, BLOCK);
    }
    if (!kept) { p_save_put(0, head, HEAD); kept = 1; }
}
