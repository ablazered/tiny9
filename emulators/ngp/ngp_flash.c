/* The cartridge: one or two flash chips at 0x200000 and 0x800000. Games save into them with AMD flash command sequences or through the BIOS. */
#include "ngp.h"

enum { READ, READ_ID, PROGRAM, ERASED };
enum { SLOT = PAGE + 16, SLOTS = (NG_CHIP + 32) / SLOT };
enum { ROOM = NG_CHIP + 8192 };
static uint64_t room[ROOM / 8];
static uint8_t *mem = (uint8_t *)room;
static uint32_t rom_len, chip_len[2];
static int paged, hand;
static int16_t slot_page[SLOTS], slot_of[256];
static uint8_t pinned[SLOTS];
static int pins;
enum { PINS_MAX = SLOTS - 8 };                      /* In a ROM of over 2 MB, writes to more pages than this limit are lost. */
static uint8_t erased[NG_ROM_MAX / NG_SECTOR];
typedef struct __attribute__((packed)) { uint64_t v; } un64;
static uint32_t used;
static uint8_t mode[2], step[2];
static int last_code = -1;
uint8_t flash_changed[NG_ROM_MAX / NG_SECTOR], flash_dirty;

uint8_t *ng_rom_buffer(void) { return (uint8_t *)room; }
/* The fill runs in steps of 64 bytes: one call from the engine into the program is limited to a million loop iterations. */
static void fill(uint8_t *p, const uint8_t *end) {
    while (p < end && (uintptr_t)p & 7) *p++ = 0xFF;
    for (; end - p >= 64; p += 64) { uint64_t *w = (uint64_t *)(void *)p; w[0] = w[1] = w[2] = w[3] = w[4] = w[5] = w[6] = w[7] = ~0ull; }
    while (p < end) *p++ = 0xFF;
}
static uint32_t where(uint32_t a) { return a < 0x400000 ? a - 0x200000 : a - 0x800000 + NG_CHIP; }
static uint32_t page_number(uint32_t c) { return c < 128 ? 128 + c : 512 + c - 128; }
static void map_page(uint32_t c, const uint8_t *p) { rd_page[page_number(c)] = p; }
static uint8_t *load(uint32_t c) {
    if (!paged) return mem + c * PAGE;
    if (slot_of[c] >= 0) return mem + slot_of[c] * SLOT;
    int s;
    do { s = hand; if (++hand == SLOTS) hand = 0; } while (pinned[s] || s == last_code);
    if (slot_page[s] >= 0) { slot_of[slot_page[s]] = -1; map_page((uint32_t)slot_page[s], 0); }
    uint8_t *p = mem + s * SLOT;
    const uint32_t at = c * PAGE;
    int n = at >= rom_len ? 0 : rom_len - at < SLOT ? (int)(rom_len - at) : SLOT;
    if (n && ng_rom_read(at, p, n)) n = 0;
    fill(p + n, p + SLOT);
    for (int i = 0; i < PAGE / NG_SECTOR; i++) if (erased[at / NG_SECTOR + (uint32_t)i]) fill(p + i * NG_SECTOR, p + (i + 1) * NG_SECTOR);
    slot_page[s] = (int16_t)c; slot_of[c] = (int16_t)s;
    return p;
}
static void map_all(int chip) {
    for (uint32_t c = (uint32_t)chip * 128; c < (uint32_t)chip * 128 + 128; c++) map_page(c, mode[chip] != READ || c * PAGE >= (uint32_t)chip * NG_CHIP + chip_len[chip] ? 0 : !paged ? mem + c * PAGE : slot_of[c] >= 0 ? mem + slot_of[c] * SLOT : 0);
}
static uint32_t chip_for(uint32_t n) { return n <= 0x80000 ? 0x80000 : n <= 0x100000 ? 0x100000 : 0x200000; }
int flash_open(uint32_t at, uint32_t len) {
    if (len < 64 || len > NG_ROM_MAX) return -1;
    rom_len = len; paged = len > NG_CHIP; hand = 0; last_code = -1; flash_dirty = 0;
    mem = (uint8_t *)room + (paged ? 0 : at);
    if (!paged) fill(mem + len, (const uint8_t *)room + sizeof room);
    used = len;
    if (!paged) for (; used >= 64; used -= 64) {
        const un64 *w = (const un64 *)(const void *)(mem + used - 64);
        if ((w[0].v & w[1].v & w[2].v & w[3].v & w[4].v & w[5].v & w[6].v & w[7].v) != ~0ull) break;
    }
    pins = 0;
    for (unsigned i = 0; i < sizeof erased; i++) erased[i] = 0;
    chip_len[0] = NG_CHIP;                          /* The ROM file does not give the chip size. The largest size is assumed until a save indicates another one. */
    chip_len[1] = paged ? chip_for(len - NG_CHIP) : 0;
    for (int i = 0; i < SLOTS; i++) { slot_page[i] = -1; pinned[i] = 0; }
    for (int i = 0; i < 256; i++) slot_of[i] = -1;
    for (unsigned i = 0; i < sizeof flash_changed; i++) flash_changed[i] = 0;
    for (int c = 0; c < 2; c++) { mode[c] = step[c] = 0; map_all(c); }
    for (int i = 0; i < 128; i++) wr_page[128 + i] = wr_page[512 + i] = 0;
    return 0;
}
static int code_of(uint32_t n) { return n == 0x80000 ? 1 : n == 0x100000 ? 2 : n ? 3 : 0; }
uint8_t flash_size_code(int chip) { return (uint8_t)code_of(chip_len[chip]); }
const uint8_t *flash_page(uint32_t page) {
    const uint32_t c = page < 256 ? page - 128 : page - 512 + 128;
    const int chip = c >= 128;
    if (c * PAGE >= (uint32_t)chip * NG_CHIP + chip_len[chip]) return 0;
    const uint8_t *p = load(c);
    if (paged) last_code = slot_of[c];
    if (mode[chip] == READ) map_page(c, p);
    return p;
}
uint8_t flash_rd(uint32_t a) {
    const uint32_t o = where(a);
    const int chip = o >= NG_CHIP;
    if (o - (uint32_t)chip * NG_CHIP >= chip_len[chip]) return chip_len[chip] ? 0xFF : 0;
    if (mode[chip] == READ_ID) switch (o & 3) {
        case 0: return 0x98;
        case 1: return chip_len[chip] == 0x80000 ? 0xAB : chip_len[chip] == 0x100000 ? 0x2C : 0x2F;
        case 2: return 0;
        default: return 0x80;
    }
    if (mode[chip] == ERASED) { mode[chip] = READ; map_all(chip); return 0xFF; }
    const uint8_t *p = load(o >> PAGE_BITS);
    if (mode[chip] == READ) map_page(o >> PAGE_BITS, p);
    return p[o & (PAGE - 1)];
}
static uint8_t *writable(uint32_t o) {
    const uint32_t c = o >> PAGE_BITS;
    if (paged && !(slot_of[c] >= 0 && pinned[slot_of[c]])) {
        if (pins == PINS_MAX) return 0;
        load(c); pinned[slot_of[c]] = 1; pins++;
    }
    flash_changed[o / NG_SECTOR] = 1; flash_dirty = 1;
    return load(c) + (o & (PAGE - 1));
}
static void erase_sector(uint32_t o) {
    const uint32_t n = o / NG_SECTOR, c = o >> PAGE_BITS;
    erased[n] = flash_changed[n] = flash_dirty = 1;
    if (!paged || slot_of[c] >= 0) { uint8_t *p = load(c) + (n * NG_SECTOR & (PAGE - 1)); fill(p, p + NG_SECTOR); }
}
int flash_has(int n) { const uint32_t o = (uint32_t)n * NG_SECTOR; return n >= 0 && n < NG_ROM_MAX / NG_SECTOR && o % NG_CHIP < chip_len[o / NG_CHIP]; }
const uint8_t *flash_sector(int n) { return load((uint32_t)n * NG_SECTOR >> PAGE_BITS) + ((uint32_t)n * NG_SECTOR & (PAGE - 1)); }
void flash_restore(int n, const uint8_t *data) {
    const uint32_t o = (uint32_t)n * NG_SECTOR;
    if (!data) { erase_sector(o); return; }
    uint8_t *p = writable(o);
    if (p) for (int i = 0; i < NG_SECTOR; i += 4) *(uint32_t *)(void *)(p + i) = *(const uint32_t *)(const void *)(data + i);
}
static void resize(uint32_t n) {
    if (paged || n < used || chip_len[0] == n) return;
    chip_len[0] = n; map_all(0);
    ng_ram[0x2C58] = ng_ram[0x2F92] = flash_size_code(0);
}
void flash_hint(unsigned block) {                   /* Games save in two 8 KB blocks near the top of the chip: 8 and 9 (4 Mbit), 16 and 17 (8 Mbit) or 32 and 33 (16 Mbit). */
    if (block == 8 || block == 9) resize(0x80000); else if (block == 16 || block == 17) resize(0x100000);
}
static void hint_address(uint32_t o) {              /* A game that writes to the chip directly keeps its save in the last 64 KB of the chip. */
    if (o >= 0x70000 && o < 0x80000) resize(0x80000); else if (o >= 0xF0000 && o < 0x100000) resize(0x100000);
}
static void erase(int chip, uint32_t o) {           /* Blocks are 64 KB, but the last 64 KB of the chip are split into blocks of 32, 8, 8 and 16 KB. */
    const uint32_t top = chip_len[chip] - 0x10000;
    uint32_t at = o & ~0xFFFFu, n = 0x10000;
    if (o >= top) { const uint32_t r = o - top; at = top + (r < 0x8000 ? 0 : r < 0xA000 ? 0x8000 : r < 0xC000 ? 0xA000 : 0xC000); n = r < 0x8000 ? 0x8000 : r < 0xC000 ? 0x2000 : 0x4000; }
    for (uint32_t i = 0; i < n; i += NG_SECTOR) erase_sector((uint32_t)chip * NG_CHIP + at + i);
}
void flash_wr(uint32_t a, uint8_t v) {
    const uint32_t full = where(a);
    const int chip = full >= NG_CHIP;
    const uint32_t o = full - (uint32_t)chip * NG_CHIP, cmd = o & 0x7FFF;
    const uint8_t was = mode[chip];
    if (!chip_len[chip]) return;
    if (mode[chip] == PROGRAM) { mode[chip] = READ; step[chip] = 0; if (!chip) hint_address(o); if (o < chip_len[chip]) { uint8_t *p = writable(full); if (p) *p &= v; } }
    else if (v == 0xF0) { mode[chip] = READ; step[chip] = 0; }
    else switch (step[chip]) {
        case 0: case 3: step[chip] = cmd == 0x5555 && v == 0xAA ? step[chip] + 1 : 0; break;
        case 1: case 4: step[chip] = cmd == 0x2AAA && v == 0x55 ? step[chip] + 1 : 0; break;
        case 2:
            step[chip] = v == 0x80 || v == 0x9A ? 3 : 0;
            mode[chip] = v == 0x90 ? READ_ID : v == 0xA0 ? PROGRAM : READ;
            break;
        default:
            step[chip] = 0; mode[chip] = READ;
            if (v == 0x30 && !chip) hint_address(o);
            if (v == 0x30 && o < chip_len[chip]) { erase(chip, o); mode[chip] = ERASED; }
            else if (v == 0x10 && cmd == 0x5555) { for (uint32_t b = 0; b < chip_len[chip]; b += NG_SECTOR) erase_sector((uint32_t)chip * NG_CHIP + b); mode[chip] = ERASED; }
            break;
    }
    if ((was == READ) != (mode[chip] == READ)) map_all(chip);
}
