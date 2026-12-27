/* Tests of the machine and the program around it, with ROMs built by the tests. Only the BIOS is downloaded. */
#include <stdio.h>
#include <string.h>
#include "ngp_prog.h"
#include "tc.h"

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint8_t cart[NP_HDR + NG_ROM_MAX], *const rom = cart + NP_HDR;
static uint32_t cart_len;
static int own_bios;
static const uint8_t none[10], nav[5];
int tc_data_read(const char *name, int off, uint8_t *dst, int len) {
    if (!strcmp(name, "bios") && own_bios) { if (off + len > 65536) len = 65536 - off; memcpy(dst, ng_bios + off, (size_t)len); if (!off) dst[0x10] ^= 0xFF; return len; }
    if (name[0] || off < 0) return -1;
    if ((uint32_t)off >= cart_len) return 0;
    const uint32_t n = cart_len - (uint32_t)off < (uint32_t)len ? cart_len - (uint32_t)off : (uint32_t)len;
    memcpy(dst, cart + off, n);
    return (int)n;
}
static void make(uint32_t len, const uint8_t *code, int n) {
    memset(cart, 0, NP_HDR + len);
    cart[0] = 1; for (int i = 0; i < 4; i++) cart[4 + i] = (uint8_t)(len >> i * 8);
    memcpy(rom, " LICENSED BY SNK CORPORATION\x40\0\x20\0", 32);
    rom[0x23] = 0x10;
    memcpy(rom + 0x40, code, (size_t)n);
    cart_len = NP_HDR + len;
}
static int start(void) { const int r = np_start((int)cart_len); while (np_notes_open()) { static const uint8_t a[5] = { 0, 0, 0, 0, 1 }; np_update(none, a); } for (int i = 0; i < 70; i++) np_update(none, nav); return r; }
static void frames(int n) { while (n--) np_update(none, nav); }
static const uint8_t STOP[] = { 0x68, 0xFE };

static void command(uint32_t base, uint8_t v) { io_wr(base + 0x5555, 0xAA); io_wr(base + 0x2AAA, 0x55); io_wr(base + 0x5555, v); }
static void test_flash(void) {
    make(0x20000, STOP, sizeof STOP);
    CHECK(start() == 0, "starts: %s", np_error());
    CHECK(tlcs_rd8(0x3FFFFF) == 0xFF && tlcs_rd8(0x800000) == 0, "empty flash is FF, no second chip");
    command(0x200000, 0x90);
    CHECK(tlcs_rd8(0x200000) == 0x98 && tlcs_rd8(0x200001) == 0x2F, "the number of a chip of 16 Mbit: %02X %02X", tlcs_rd8(0x200000), tlcs_rd8(0x200001));
    io_wr(0x200000, 0xF0);
    CHECK(tlcs_rd8(0x200001) == 'L', "memory again");
    command(0x200000, 0xA0); io_wr(0x3FA010, 0x5A);
    command(0x200000, 0xA0); io_wr(0x3FA010, 0xF0);
    CHECK(tlcs_rd8(0x3FA010) == 0x50, "programming only clears bits: %02X", tlcs_rd8(0x3FA010));
    command(0x200000, 0xA0); io_wr(0x3F9FFF, 1); command(0x200000, 0xA0); io_wr(0x3FC000, 2);
    command(0x200000, 0x80); io_wr(0x205555, 0xAA); io_wr(0x202AAA, 0x55); io_wr(0x3FA000, 0x30);
    CHECK(tlcs_rd8(0x3FA010) == 0xFF && tlcs_rd8(0x3FA010) == 0xFF && tlcs_rd8(0x3F9FFF) == 1 && tlcs_rd8(0x3FC000) == 2, "one block of 8 KB is erased, its neighbors stay");
    flash_hint(17);
    CHECK(flash_size_code(0) == 2 && tlcs_rd8(0x3FA010) == 0xFF && ng_ram[0x2C58] == 2, "block 17: a chip of 8 Mbit");
}
/* Save as in a game: system calls 8 (erase block RB3) and 6 (write RBC3 * 256 bytes from XHL3 to XDE3) on chip RA3. */
static const uint8_t SAVE[] = {
    0xC7, 0x31, 0x03, 8, 0xC7, 0x30, 0x03, 0, 0xC7, 0x35, 0x03, 33, 0xF9,
    0xC7, 0x31, 0x03, 6, 0xC7, 0x30, 0x03, 0, 0xD7, 0x34, 0x03, 1, 0, 0xE7, 0x3C, 0x03, 0x00, 0x40, 0, 0, 0xE7, 0x38, 0x03, 0x00, 0xA0, 0x1F, 0, 0xF9, 0x68, 0xFE };
static void test_save(void) {
    uint8_t code[80];
    static const uint8_t FILL[] = { 0x44, 0x00, 0x40, 0, 0, 0x21, 0, 0xF5, 0xF0, 0x41, 0xC9, 0x61, 0x6E, 0xF9 };      /* ld XIX,4000h / ld A,0 / L: ld (XIX+),A / inc 1,A / jr NZ,L */
    memcpy(code, FILL, sizeof FILL); memcpy(code + sizeof FILL, SAVE, sizeof SAVE);
    make(0x40000, code, sizeof FILL + sizeof SAVE);
    start(); frames(10);
    int ok = 1;
    for (int i = 0; i < 256; i++) ok &= tlcs_rd8(0x3FA000 + (uint32_t)i) == i;
    CHECK(ok, "the BIOS wrote 256 bytes: %02X %02X %02X, status %02X", tlcs_rd8(0x3FA000), tlcs_rd8(0x3FA001), tlcs_rd8(0x3FA0FF), (unsigned)cpu9.bank[3][XWA] & 0xFF);
    CHECK(tlcs_rd8(0x3FA100) == 0xFF && tlcs_rd8(0x3F9FFF) == 0xFF, "and nothing else");
    frames(40);                                     /* The save area is written after a period without writes to the cartridge. */
    memcpy(rom + 0x40, STOP, sizeof STOP);
    /* The first 16 KB identify the game of a save, so changed code counts as another game. */
    start(); CHECK(tlcs_rd8(0x3FA001) == 0xFF, "another game does not get the save");
    memcpy(rom + 0x40, code, sizeof STOP);
    memcpy(rom + 0x40, code, sizeof FILL + sizeof SAVE);
    start();
    ok = 1;
    for (int i = 0; i < 256; i++) ok &= tlcs_rd8(0x3FA000 + (uint32_t)i) == i;
    CHECK(ok, "the save is there at the next start");
    static uint8_t noise[NG_SECTOR];
    uint32_t x = 1;
    for (int i = 0; i < NG_SECTOR; i++) { x = x * 1103515245u + 12345u; noise[i] = (uint8_t)(x >> 16); }
    flash_restore(254, noise); frames(60); start();
    CHECK(!memcmp(flash_sector(254), noise, NG_SECTOR), "a sector of noise comes back");
}
static void test_many(void) {                       /* A byte in each of 200 sectors is more than one update can pack or unpack. */
    make(0x200000, STOP, sizeof STOP); start();
    for (uint32_t i = 0; i < 200; i++) { command(0x200000, 0xA0); io_wr(0x204000 + i * NG_SECTOR, 0x00); }
    rom[0x4000] = 1;
    frames(120); start();
    int ok = 0;
    for (uint32_t i = 0; i < 200; i++) ok += flash_changed[2 + i];
    CHECK(ok == 200, "%d of 200 sectors came back", ok);
    uint8_t bad[14] = { 0 };
    tc_save_get(0, bad, 12); bad[8] = 2; bad[9] = bad[10] = bad[11] = 0; bad[12] = 0x2C; bad[13] = 0x81;
    tc_save_put(0, bad, 14);
    CHECK(start() == 0 && np_loaded(), "a save with a sector that is not there");
    make(0x80000, STOP, sizeof STOP); start();
    memset(ng_rom_buffer() + NP_HDR + 0x70000, 7, 0x10000);
    command(0x200000, 0x80); io_wr(0x205555, 0xAA); io_wr(0x202AAA, 0x55); io_wr(0x27A000, 0x30); tlcs_rd8(0x27A000);
    CHECK(tlcs_rd8(0x27A000) == 0xFF && tlcs_rd8(0x279FFF) == 7 && tlcs_rd8(0x27C000) == 7, "a game of 4 Mbit that erases by itself loses 8 KB only");
}
static void test_bank_loop(void) {
    static const uint8_t CODE[] = { 0xC7, 0x34, 0x03, 200, 0xC7, 0x34, 0x69, 0x6E, 0xFB, 0xF1, 0x00, 0x40, 0x00, 0x42, 0x68, 0xFE };
    make(0x10000, CODE, sizeof CODE); start(); frames(1);
    CHECK(tlcs_rd8(0x4000) == 0x42, "200 turns in the first frame");
    static const uint8_t DATE[8] = { 1, 0x28, 2, 0x28, 0x23, 0x59, 0x59, 1 };
    for (uint32_t i = 0; i < 8; i++) io_wr(0x90 + i, DATE[i]);
    frames(61);
    CHECK(tlcs_rd8(0x92) == 2 && tlcs_rd8(0x93) == 0x29, "28 February 2028 is followed by %02X-%02X", tlcs_rd8(0x92), tlcs_rd8(0x93));
    io_wr(0x94, 0x23); io_wr(0x95, 0x59); io_wr(0x96, 0x59); frames(61);
    CHECK(tlcs_rd8(0x92) == 3 && tlcs_rd8(0x93) == 1, "and 29 February by %02X-%02X", tlcs_rd8(0x92), tlcs_rd8(0x93));
}
static void test_large(void) {
    static const uint8_t SUM[] = {
        0x41, 0, 0, 0, 0,
        0x44, 0xFE, 0x3F, 0x20, 0,
        0x32, 128, 0,
        0x94, 0x20, 0xE8, 0x12, 0xE8, 0x81,         /* L: ld WA,(XIX) / extz XWA / add XBC,XWA */
        0xEC, 0xC8, 0x00, 0x40, 0, 0,
        0xDA, 0x1C, 0xF1,
        0x44, 0xFE, 0x3F, 0x80, 0, 0x32, 128, 0,
        0x94, 0x20, 0xE8, 0x12, 0xE8, 0x81, 0xEC, 0xC8, 0x00, 0x40, 0, 0, 0xDA, 0x1C, 0xF1,
        0xF1, 0x00, 0x40, 0x61, 0x68, 0xFE };
    make(NG_ROM_MAX, SUM, sizeof SUM);
    uint32_t want = 0;
    for (uint32_t p = 0; p < 256; p++) { rom[p * PAGE + PAGE - 2] = (uint8_t)(p * 7); rom[p * PAGE + PAGE - 1] = (uint8_t)p; want += (uint8_t)(p * 7) + p * 256; }
    memcpy(rom + 5 * PAGE - 4, "\x00\x00\x1B\x40", 4); rom[5 * PAGE] = 0; rom[5 * PAGE + 1] = 0x20;     /* page 4 ends in the middle of jp 200040h */
    want += 0x401B - (4 * 7 + 4 * 256);
    CHECK(start() == 0, "a ROM of 4 MB starts: %s", np_error());
    cpu9.pc = 0x200000 + 5 * PAGE - 4;
    frames(3);
    CHECK(tlcs_rd32(0x4000) == want, "the sum over all pages: %08X, should be %08X", (unsigned)tlcs_rd32(0x4000), (unsigned)want);
    CHECK(tlcs_rd8(0x9FFFFF) == 255 && tlcs_rd8(0x203FFF) == 0, "the last byte of the second chip");
    command(0x800000, 0xA0); io_wr(0x9FA000, 0);
    for (uint32_t p = 0; p < 256; p++) tlcs_rd8((p < 128 ? 0x200000 : 0x600000) + p * PAGE);
    CHECK(tlcs_rd8(0x9FA000) == 0 && flash_changed[(NG_CHIP + 0x1FA000) / NG_SECTOR], "a written page stays in memory");
    command(0x200000, 0x80); io_wr(0x205555, 0xAA); io_wr(0x202AAA, 0x55); io_wr(0x205555, 0x10); tlcs_rd8(0x200000);
    int empty = 1;
    for (uint32_t p = 0; p < 128; p++) empty &= tlcs_rd8(0x200000 + p * PAGE) == 0xFF && tlcs_rd8(0x202000 + p * PAGE + 5) == 0xFF;
    CHECK(empty && tlcs_rd8(0x9FA000) == 0, "the whole first chip is erased");
    for (uint32_t p = 0; p < 256; p++) { command(p < 128 ? 0x200000 : 0x800000, 0xA0); io_wr((p < 128 ? 0x200000 : 0x600000) + p * PAGE + 9, 0); }
    CHECK(tlcs_rd8(0x200009) == 0, "256 written pages do not stop the machine");
    cart_len++; cart[4] = 1;
    CHECK(np_start((int)cart_len) == -1, "a longer ROM is refused");
}
static void test_time(void) {
    make(0x10000, STOP, sizeof STOP); start(); frames(2);
    cpu9.iff = 0; irq_look = 1;
    ng_io[0x71] = 0; ng_io[0x73] = 0;               /* No interrupt for the processor: the interrupt lines go to the DMA channels. */
    cpu9.dmam[0] = 0x14; cpu9.dmas[0] = 0; cpu9.dmac[0] = 0; ng_io[0x7C] = 16;
    cpu9.dmam[1] = 0x14; cpu9.dmas[1] = 0; cpu9.dmac[1] = 0; ng_io[0x7D] = 17;
    io_wr(0x24, 0x04); io_wr(0x22, 1); io_wr(0x23, 10); io_wr(0x20, 0x83);          /* Timer 0: horizontal blank input, count 1. Timer 1: prescaler input, count 10. */
    frames(1);
    const uint32_t h = cpu9.dmas[0], t = cpu9.dmas[1];
    frames(60);
    CHECK(h == 152, "%u horizontal blanks in a frame", (unsigned)h);
    CHECK(cpu9.dmas[1] - t >= 60 * NG_FRAME / 1280 - 1 && cpu9.dmas[1] - t <= 60 * NG_FRAME / 1280 + 1, "timer 1 ended %u times in 60 frames, should be %d", (unsigned)(cpu9.dmas[1] - t), 60 * NG_FRAME / 1280);
    io_wr(0x24, 0x44); io_wr(0x22, 0); io_wr(0x23, 1); io_wr(0x24, 0x45);           /* The two timers as a 16-bit pair: 256 edges of the prescaler. */
    const uint32_t a = cpu9.dmas[1];
    frames(60);
    CHECK(cpu9.dmas[1] - a >= 60 * NG_FRAME / 32768 - 1 && cpu9.dmas[1] - a <= 60 * NG_FRAME / 32768 + 1, "the pair ended %u times, should be %d", (unsigned)(cpu9.dmas[1] - a), 60 * NG_FRAME / 32768);
}
static void test_lines(void) {
    make(0x10000, STOP, sizeof STOP); start(); frames(2);
    for (uint32_t i = 0; i < 0x1000; i++) io_wr(0x9000 + i, 0);
    for (uint32_t i = 0; i < 16; i++) { io_wr(0xA000 + i, 0); io_wr(0xA010 + i, i & 1 ? 0xC0 : 0); }
    for (uint32_t y = 0; y < 32; y++) { io_wr(0x9000 + y * 64, 1); }
    for (uint32_t i = 0; i < 256; i++) io_wr(0x8800 + i, 0);
    io_wr(0x8002, 0); io_wr(0x8003, 0); io_wr(0x8004, 160); io_wr(0x8005, 152); io_wr(0x8118, 0x80); io_wr(0x83E0, 0); io_wr(0x83E1, 0); io_wr(0x8286, 0xFF); io_wr(0x8287, 0x0F);
    for (uint32_t i = 0; i < 152; i++) tlcs_wr8(0x5000 + i, (uint8_t)(0 - i));       /* Table entry i moves the column to x = i. A frame begins at line 0, so the first blank of a frame is that of line 1 and serves line 2. */
    cpu9.iff = 0; irq_look = 1; ng_io[0x71] = ng_io[0x73] = 0;
    io_wr(0x24, 0); io_wr(0x22, 1); io_wr(0x20, 0x81);
    cpu9.dmam[0] = 8; cpu9.dmas[0] = 0x5000; cpu9.dmad[0] = 0x8032; cpu9.dmac[0] = 152;
    ng_io[0x7C] = 16; cpu9.dmas[0] = 0x5000; cpu9.dmac[0] = 152;
    ng_frame(0, 1);
    int right = 0;
    for (int y = 2; y < 150; y++) { int x = 0; while (x < NG_W && !ng_pixels[y * NG_W + x]) x++; right += x == y - 2; }
    CHECK(right == 148, "the column follows the line in %d of 148 lines", right);
}
static void test_refusals(void) {
    make(0x10000, STOP, sizeof STOP); rom[0x23] = 7;
    CHECK(np_start((int)cart_len) == -1 && np_error() && !np_loaded(), "a wrong header");
    make(0x10000, STOP, sizeof STOP); cart_len--;
    CHECK(np_start((int)cart_len) == -1, "a short cart");
    uint8_t *b = np_buffer(0x10000);
    memset(b, 1, 0x10000); np_file();
    CHECK(np_start(0x10000) == 0 && !np_loaded() && strstr(np_error(), "BIOS"), "a BIOS alone is no game");
    make(0x20000, STOP, sizeof STOP);
    own_bios = 1; start(); CHECK(tlcs_rd8(0xFF0010) == (ng_bios[0x10] ^ 0xFF), "the player's own BIOS is used");
    own_bios = 0; start(); CHECK(tlcs_rd8(0xFF0010) == ng_bios[0x10], "and ours without it");
    CHECK(!np_buffer(NG_ROM_MAX), "a body that does not fit is not taken");
}
int main(void) {
    test_flash(); test_save(); test_many(); test_bank_loop(); test_large(); test_time(); test_lines(); test_refusals();
    printf("test_ngp: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
