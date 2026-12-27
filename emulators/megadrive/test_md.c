/* Tests of the Mega Drive machine with ROMs and register values made by the test code. */
#include <stdio.h>
#include <string.h>
#include "md.h"

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint8_t rom[0x480000];
static uint32_t reads;
static int read_rom(uint32_t at, uint8_t *d, uint32_t n) { reads++; memcpy(d, rom + at, n); return (int)n; }
static void put16(uint32_t a, uint32_t v) { rom[a] = (uint8_t)(v >> 8); rom[a + 1] = (uint8_t)v; }
static void put32(uint32_t a, uint32_t v) { put16(a, v >> 16); put16(a + 2, v); }
/* A ROM with the words of `code` at 0x200. The last word of each 64 KB piece is the piece number. */
static void make(uint32_t len, const uint16_t *code, int n) {
    memset(rom, 0, sizeof rom);
    put32(0, 0xFFFE00); put32(4, 0x200);
    for (int i = 2; i < 64; i++) put32((uint32_t)i * 4, 0x3F0);
    put16(0x3F0, 0x4E73);
    memcpy(rom + 0x100, "SEGA MEGA DRIVE ", 16);
    memcpy(rom + 0x1F0, "JUE", 3);
    for (uint32_t b = 0; b * MD_SLOT < len; b++) put16(b * MD_SLOT + 0xFFFE, b);
    for (int i = 0; i < n; i++) put16(0x200 + (uint32_t)i * 2, code[i]);
}
static uint32_t ram16(uint32_t a) { return *(const uint16_t *)(const void *)(md_ram + a); }
static void ctrl(uint32_t v) { mv_write(4, v >> 16); mv_write(4, v & 0xFFFF); }
static void vreg(int r, int v) { mv_write(4, 0x8000u | (uint32_t)r << 8 | (uint32_t)v); }
static void to_vram(uint32_t a) { ctrl(0x40000000u | (a & 0x3FFF) << 16 | a >> 14); }
static void color(int i, uint32_t v) { ctrl(0xC0000000u | (uint32_t)i << 17); mv_write(0, v); }
static void solid(int tile, int c) { to_vram((uint32_t)tile * 32); for (int i = 0; i < 16; i++) mv_write(0, (uint32_t)c * 0x1111u); }
static void frame(void) { for (int l = 0; l < 262; l++) mv_line(l, 1); }
static int px(int x, int y) { return mv_tones[mv_pixels[y * MD_W + x]]; }
static int raw(int x, int y) { return mv_pixels[y * MD_W + x]; }

static void test_memory(void) {
    static const uint16_t CODE[] = {
        0x33F9, 0x003F, 0xFFFE, 0x00FF, 0x0000,
        0x33F9, 0x001F, 0xFFFE, 0x00FF, 0x0002,
        0x33FC, 0x1234, 0x0020, 0x0000,                  /* Battery RAM is off: the write to $200000 has no effect. */
        0x33F9, 0x0020, 0x0000, 0x00FF, 0x0004,
        0x13FC, 0x0001, 0x00A1, 0x30F1,                  /* Turn battery RAM on. */
        0x33FC, 0x1234, 0x0020, 0x0000,
        0x33F9, 0x0020, 0x0000, 0x00FF, 0x0006,
        0x13FC, 0x0008, 0x00A1, 0x30FF,                  /* Bank 8 in the last 512 KB puts piece 0x47 at $3FFFFE. */
        0x33F9, 0x003F, 0xFFFE, 0x00FF, 0x0008,
        0x60FE };
    make(sizeof rom, CODE, sizeof CODE / 2);
    memcpy(rom + 0x1B0, "RA\xF8\x20", 4); put32(0x1B4, 0x200001); put32(0x1B8, 0x20FFFF);
    reads = 0;
    CHECK(md_load(read_rom, sizeof rom, 0, 0) == 0, "loads: %s", md_error());
    md_frame(0, 1);
    CHECK(ram16(0) == 0x3F && ram16(2) == 0x1F, "the ROM: %X %X", ram16(0), ram16(2));
    CHECK(ram16(4) == 0x0000 && ram16(6) == 0x3434, "battery RAM on the odd bytes, switched by A130F1: %X %X", ram16(4), ram16(6));
    CHECK(ram16(8) == 0x47, "the banks of 512 KB: %X", ram16(8));
    CHECK(reads == 5, "only the pieces that are used are read: %u", reads);
    uint32_t n;
    CHECK(md_sram(&n)[0] == 0x34 && n == MD_SRAM && md_sram_dirty() && !md_sram_dirty(), "the battery RAM is reported");
    static const uint16_t WALK[] = {
        0x7001,
        0x41F9, 0x0000, 0xFFFE,
        0x43F9, 0x00FF, 0x0000,
        0x323C, 0x003F,
        0x32D0, 0xD1FC, 0x0001, 0x0000,
        0x51C9, 0xFFF6, 0x51C8, 0xFFE6, 0x60FE };
    make(0x400000, WALK, sizeof WALK / 2);
    md_load(read_rom, 0x400000, 0, 0);
    md_frame(0, 0);
    int ok = 1;
    for (uint32_t i = 0; i < 64; i++) ok &= ram16(i * 2) == i;
    CHECK(ok && md_count.loads > 64, "a ROM of 4 MB in 1.75 MB of memory (%u pieces read)", md_count.loads);
    CHECK(md_load(read_rom, 100, 0, 0) == -1 && md_error(), "a file of 100 bytes is refused");
    make(0x20000, CODE, 10);
    memcpy(md_buffer() + 16, rom, 0x20000);
    md_load(0, 0x20000, 0, 16);
    CHECK((md_read16(0x1FFFE)) == 1 && md_read16(0x200) == 0x33F9, "a file handed over whole");
    uint8_t *b = md_buffer() + 512;
    for (uint32_t k = 0; k < 0x20000; k += 0x4000) for (uint32_t i = 0; i < 0x2000; i++) { b[k + i] = rom[k + i * 2 + 1]; b[k + 0x2000 + i] = rom[k + i * 2]; }
    md_load(0, 0x20000, 1, 512);
    CHECK((md_read16(0x1FFFE)) == 1 && md_read16(0x200) == 0x33F9 && md_read16(0x100) == 0x5345, "a dump of the Super Magic Drive: %X", md_read16(0x100));
}
static void screen_on(void) {
    static const uint16_t STOP[] = { 0x60FE };
    make(0x20000, STOP, 1); md_load(read_rom, 0x20000, 0, 0);
    vreg(0, 4); vreg(1, 0x54); vreg(2, 0x30); vreg(3, 0x3C); vreg(4, 7); vreg(5, 0x6C); vreg(7, 0); vreg(11, 0); vreg(12, 0x81); vreg(13, 0x37); vreg(15, 2); vreg(16, 1);      /* VRAM: plane A at C000, window at F000, plane B at E000, sprites at D800, scroll at DC00. The planes are 64x32. */
    color(1, 0xEEE); color(2, 0x666); color(17, 0xEEE);
    solid(1, 1); solid(2, 2);
}
static void cell(uint32_t names, int x, int y, uint32_t v) { to_vram(names + (uint32_t)(y * 64 + x) * 2); mv_write(0, v); }
static void sprite(int i, int x, int y, int size, uint32_t tile, int next) { to_vram(0xD800 + (uint32_t)i * 8); mv_write(0, (uint32_t)y + 128); mv_write(0, (uint32_t)(size << 8 | next)); mv_write(0, tile); mv_write(0, (uint32_t)x + 128); }
static void test_planes(void) {
    screen_on();
    cell(0xC000, 5, 3, 1); cell(0xE000, 5, 3, 2); cell(0xE000, 6, 3, 2);
    frame();
    const int gray = px(50, 25);
    CHECK(px(40, 24) == 127 && px(47, 31) == 127 && px(39, 24) == 0 && px(40, 32) == 0 && gray > 40 && gray < 70, "plane A over B: %d %d", px(40, 24), gray);
    cell(0xE000, 5, 3, 0x8002); frame();
    CHECK(px(40, 24) == gray, "a tile of B in front");
    cell(0xE000, 5, 3, 0); cell(0xE000, 6, 3, 0);
    to_vram(0xDC00); mv_write(0, 13); ctrl(0x40000010); mv_write(0, 4); frame();
    CHECK(px(53, 20) == 127 && px(60, 27) == 127 && px(52, 20) == 0 && px(61, 20) == 0 && px(53, 28) == 0, "scrolled by 13 and 4");
    vreg(11, 3); to_vram(0xDC00 + 22 * 4); mv_write(0, 20); frame();
    CHECK(px(60, 22) == 127 && px(67, 22) == 127 && px(59, 22) == 0 && px(40, 23) == 127, "every line its own scroll");
    vreg(11, 0); vreg(18, 2); to_vram(0xF000 + (64 + 5) * 2); mv_write(0, 1); frame();
    CHECK(px(40, 8) == 127 && px(40, 16) == 0 && px(53, 20) == 127, "the window does not scroll");
}
static void test_sprites(void) {
    screen_on();
    sprite(0, 10, 50, 0, 0x2001, 1); sprite(1, 14, 54, 0, 2, 2); sprite(2, 100, 50, 5, 1, 0);
    solid(3, 1); solid(4, 1);
    mv_read(4); frame();
    CHECK(px(10, 50) == 127 && px(17, 57) == 127 && px(20, 60) > 40 && px(20, 60) < 70 && px(99, 50) == 0 && px(107, 57) == 127, "sprites, the first is on top");
    CHECK((mv_sprites[50][0] & 1u << 10) && !(mv_sprites[50][0] & 1u << 9), "the map of the sprites");
    CHECK(mv_read(4) & 32, "two sprites meet: the flag");
    for (int i = 0; i < 24; i++) sprite(i, i * 12, 50, 0, 1, i < 23 ? i + 1 : 0);
    mv_read(4); frame();
    CHECK(px(19 * 12, 50) == 127 && px(20 * 12, 50) == 0 && mv_read(4) & 64, "20 sprites on a line, the flag for more");
    /* Shadow and highlight: a sprite of color 63 darkens, color 62 lightens. A tile in front is not in shadow. */
    vreg(12, 0x89); color(63, 0xEEE); solid(5, 15); solid(6, 14);
    cell(0xE000, 1, 1, 0x8002); cell(0xE000, 2, 1, 0x8002); cell(0xE000, 4, 1, 2);
    sprite(0, 8, 8, 0, 0xE005, 1); sprite(1, 16, 8, 0, 0xE006, 0); frame();
    CHECK(raw(8, 8) == 64 + 2 && raw(16, 8) == 128 + 2 && raw(32, 8) == 64 + 2, "shadow and highlight: %d %d %d", raw(8, 8), raw(16, 8), raw(32, 8));
}
static void test_dma(void) {
    screen_on();
    for (int i = 0; i < 16; i++) *(uint16_t *)(void *)(md_ram + i * 2) = 0x2222;
    vreg(19, 16); vreg(20, 0); vreg(21, 0); vreg(22, 0x80); vreg(23, 0x7F);           /* DMA of 16 words from FF0000 */
    ctrl(0x40000080u | 7 * 32 << 16);
    ctrl(7 * 32 << 16);
    CHECK(mv_read(0) == 0x2222 && mv_read(4) & 2, "a transfer from RAM, busy after it");
    vreg(15, 1); vreg(19, 31); vreg(20, 0); vreg(23, 0x80); ctrl(0x40000080u | 8 * 32 << 16); mv_write(0, 0x5500);
    vreg(15, 2); ctrl((8 * 32 + 30) << 16);
    CHECK((mv_read(0) & 0xFF00) == 0x5500, "a fill");
    vreg(15, 1); vreg(19, 32); vreg(21, 8 * 32 & 255); vreg(22, 1); vreg(23, 0xC0); ctrl(0x000000C0u | 9 * 32 << 16);
    vreg(15, 2); ctrl((9 * 32 + 8) << 16);
    CHECK(mv_read(0) == 0x5555, "a copy");
    color(5, 0xEEE); ctrl(0x00000020u | 5 << 17);
    CHECK(mv_read(0) == 0xEEE, "a color read back");
}
static void test_run(void) {
    /* Frame interrupts are counted at FF0000, line interrupts at FF0002. The Z80 writes 5A to its RAM and the 68000 reads the byte. */
    static const uint16_t CODE[] = {
        0x33FC, 0x8014, 0x00C0, 0x0004, 0x33FC, 0x8174, 0x00C0, 0x0004, 0x33FC, 0x8A09, 0x00C0, 0x0004, 0x33FC, 0x8C81, 0x00C0, 0x0004,
        0x33FC, 0x0100, 0x00A1, 0x1200, 0x33FC, 0x0100, 0x00A1, 0x1100,           /* Release the Z80 reset and take the Z80 bus. */
        0x13FC, 0x003E, 0x00A0, 0x0000, 0x13FC, 0x005A, 0x00A0, 0x0001,
        0x13FC, 0x0032, 0x00A0, 0x0002, 0x13FC, 0x0000, 0x00A0, 0x0003, 0x13FC, 0x0010, 0x00A0, 0x0004,
        0x13FC, 0x0018, 0x00A0, 0x0005, 0x13FC, 0x00FE, 0x00A0, 0x0006,
        0x33FC, 0x0000, 0x00A1, 0x1200, 0x33FC, 0x0100, 0x00A1, 0x1200, 0x33FC, 0x0000, 0x00A1, 0x1100,      /* Reset the Z80 and release the bus to start the Z80 program. */
        0x46FC, 0x2000,
        0x303C, 0x0400, 0x51C8, 0xFFFE,
        0x33FC, 0x0100, 0x00A1, 0x1100, 0x13F9, 0x00A0, 0x1000, 0x00FF, 0x0004,
        0x60FE };
    make(0x20000, CODE, sizeof CODE / 2);
    put32(30 * 4, 0x400); put32(28 * 4, 0x410);
    put16(0x400, 0x5279); put32(0x402, 0xFF0000); put16(0x406, 0x4E73);
    put16(0x410, 0x5279); put32(0x412, 0xFF0002); put16(0x416, 0x4E73);
    md_load(read_rom, 0x20000, 0, 0);
    for (int i = 0; i < 11; i++) md_frame(0, 1);
    CHECK(ram16(0) == 11, "a frame interrupt every frame: %u in 11", ram16(0));
    CHECK(ram16(2) >= 22 * 10 && ram16(2) <= 22 * 11 + 1, "a line interrupt every 10 lines: %u", ram16(2));
    CHECK(ram16(4) >> 8 == 0x5A, "the Z80 ran and the 68000 reads its memory: %X", ram16(4));
    const int16_t *s;
    CHECK(md_sound(&s) >= 365 && md_sound(&s) <= 370, "%d samples a frame", md_sound(&s));
}
int main(void) {
    test_memory(); test_planes(); test_sprites(); test_dma(); test_run();
    printf("test_md: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
