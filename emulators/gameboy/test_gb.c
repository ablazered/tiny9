#include <stdio.h>
#include <string.h>
#include "gb_apu.h"
#include "gb_core.h"
#include "gb_prog.h"
#include "gb_save.h"
#include "tc.h"
#include "pic.h"

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { ROM_BYTES = 8 * 0x4000 };
static uint8_t rom[ROM_BYTES];
/* Peanut-GB refuses a cartridge with a wrong header checksum. */
static void make(int type, int ram, char title, const char *hex) {
    memset(rom, 0, sizeof rom);
    rom[0x100] = 0xC3; rom[0x101] = 0x50; rom[0x102] = 0x01;
    rom[0x134] = (uint8_t)title; rom[0x147] = (uint8_t)type; rom[0x149] = (uint8_t)ram;
    uint8_t c = 0;
    for (int i = 0x134; i <= 0x14C; i++) c = (uint8_t)(c - rom[i] - 1);
    rom[0x14D] = c;
    for (int at = 0x150; hex[0] && hex[1]; hex += 2) { unsigned v; sscanf(hex, "%2x", &v); rom[at++] = (uint8_t)v; }
}
#define WRITE_LOOP "3E0AEA00003E42EA05A018FB"    /* Machine code: enable cartridge RAM, then write 0x42 to 0xA005 forever. */
static const uint8_t none[10], press_a[5] = { 0, 0, 0, 0, 1 };
static void start(void) {
    uint8_t *b = gp_buffer(GP_HDR + ROM_BYTES);
    memset(b, 0, GP_HDR);
    b[0] = 1; b[4] = (uint8_t)(ROM_BYTES & 255); b[5] = (uint8_t)(ROM_BYTES >> 8); b[6] = (uint8_t)(ROM_BYTES >> 16);
    memcpy(b + GP_HDR, rom, ROM_BYTES);
    int r = gp_start(GP_HDR + ROM_BYTES);
    CHECK(r == 0, "the program starts: %s", gp_error() ? gp_error() : "-");
    CHECK(gp_notes_open(), "the notices (the machine's license) are shown first");
    gp_update(none, press_a);
    CHECK(!gp_notes_open(), "A closes the notices");
}
static void run(int frames) { int ch; for (int i = 0; i < frames; i++) { gp_update(none, (const uint8_t[5]){ 0 }); gp_picture(&ch); gp_drawn(); } }

static void test_program_skip(void) {
    make(0, 0, 'S', "18FE");
    start();
    uint8_t nav[5] = { 0 };
    int ch, none_in_row = 0, worst = 0, pics = 0;
    for (int i = 0; i < 10; i++) { gp_update(none, nav); gp_picture(&ch); gp_drawn(); pics += ch; }
    CHECK(pics == 10, "on time: every update has a picture (%d of 10)", pics);
    gp_update(none, nav); gp_update(none, nav); gp_picture(&ch); gp_drawn();
    pics = 0;
    for (int i = 0; i < 12; i++) {
        gp_update(none, nav); gp_picture(&ch); gp_drawn();
        pics += ch; none_in_row = ch ? 0 : none_in_row + 1; if (none_in_row > worst) worst = none_in_row;
    }
    CHECK(pics >= 5 && pics <= 7 && worst == 1, "late: every second update has a picture (%d of 12, longest gap %d)", pics, worst);
    pics = 0;
    for (int i = 0; i < 6; i++) { gp_update(none, nav); gp_picture(&ch); gp_drawn(); pics += ch; }
    CHECK(pics == 6, "on time again: every update has a picture (%d of 6)", pics);
}
static int ink_of(int mode) {
    while (tc_pic_mode() != mode) tc_pic_mode_step(1);
    tc_cls(0);
    tc_blit_pal(gb_screen(), GB_H * GB_PIC_ROW, GB_W, GB_H, GB_PIC_ROW, 0, 0, gb_palette(), 16, TC_PAL_BPP2 | TC_OPAQUE);
    int ink = 0;
    for (int y = 0; y < GB_H; y++) for (int x = 0; x < GB_W; x++) ink += tc_pget(x, y);
    return ink;
}
static void test_screen(void) {
    static uint8_t line[GB_W];
    tc_set_screen(GB_W, GB_H);
    tc_color(7);
    for (int i = 0; i < GB_W; i++) line[i] = (uint8_t)((i & 3) | 0x20 * (i & 1));
    for (int y = 0; y < GB_H; y++) gb_line(y, line);
    CHECK(gb_screen()[0] == 0x1B && gb_screen()[GB_PIC_ROW - 1] == 0x1B && gb_screen()[(GB_H - 1) * GB_PIC_ROW] == 0x1B, "4 shades packed 2 bits a pixel, first pixel in the high bits: %02X", gb_screen()[0]);
    CHECK(gb_palette()[0] == 255 && gb_palette()[4] == 170 && gb_palette()[8] == 85 && gb_palette()[12] == 0 && gb_palette()[3] == 0, "palette: white, light gray, dark gray, black");
    const int px = GB_W * GB_H;
    for (int shade = 0; shade < 4; shade++) {
        memset(line, shade, sizeof line);
        for (int y = 0; y < GB_H; y++) gb_line(y, line);
        const int sixteenths = ink_of(TC_PIC_TONES) * 16 / px;
        CHECK(sixteenths == (shade == 0 ? 0 : shade == 1 ? 4 : shade == 2 ? 12 : 16), "tones: shade %d inks %d of 16 pixels", shade, sixteenths);
        CHECK(ink_of(TC_PIC_THRESHOLD) == (shade >= 2 ? px : 0), "threshold: shades 2 and 3 are ink (shade %d: %d)", shade, ink_of(TC_PIC_THRESHOLD));
    }
    while (tc_pic_mode() != TC_PIC_TONES) tc_pic_mode_step(1);
}
static int saved_byte(int entry) { uint8_t b; tc_save_get(0x100 + (entry ? 0x8000 + (entry - 1) * 0x2000 : 0) + 5, &b, 1); return b; }
static void test_save(void) {
    make(0x13, 3, 'A', WRITE_LOOP);
    start();
    run(59);
    CHECK(saved_byte(0) == 0, "nothing is handed over before a second has passed: %02X", saved_byte(0));
    run(1);
    CHECK(saved_byte(0) == 0x42, "after a second the RAM is in the save area: %02X", saved_byte(0));
    uint8_t mark = 0x77;
    tc_save_put(0x100 + 5, &mark, 1);
    run(180);
    CHECK(saved_byte(0) == 0x77, "the same RAM is not handed over again: %02X", saved_byte(0));
    make(0x13, 3, 'A', "18FE"); start();
    uint32_t n; uint8_t *ram = gbc_sram(&n);
    CHECK(n == 0x8000 && ram[5] == 0x77, "the save of the same cartridge comes back: %02X", ram ? ram[5] : 0);
    uint8_t head0[64], head1[64];
    tc_save_get(0, head0, 64);
    make(0x13, 3, 'B', "18FE"); start();
    ram = gbc_sram(&n);
    CHECK(ram[5] == 0, "another cartridge gets its own RAM, zeroed: %02X", ram[5]);
    run(180);
    tc_save_get(0, head1, 64);
    CHECK(!memcmp(head0, head1, 64) && saved_byte(0) == 0x77, "opening and running a game that writes nothing changes nothing in the save area");
    make(0x13, 3, 'B', WRITE_LOOP); start(); run(60);
    make(0x13, 3, 'A', "18FE"); start();
    ram = gbc_sram(&n);
    CHECK(ram[5] == 0, "the one 32 KB slot is shared: a later game that saves replaces the earlier one's save (documented limit): %02X", ram[5]);
}
static void test_sound_hooks(void) {
    gb_chan_t c;
    make(0, 0, 'N', "3EF0EA12FF3E3EEA11FF3EC0EA14FF18FE");
    start(); run(2);
    gb_apu_chan(0, &c);
    CHECK(!c.on, "a length of 2 runs out within the first frame: the sequencer is clocked");
    make(0, 0, 'N', "3EF1EA12FF3E80EA14FF18FE");
    start(); run(3);
    gb_apu_chan(0, &c);
    CHECK(c.on && c.vol >= 11 && c.vol <= 13, "the envelope of channel 1 fell by one per 64th of a second, 3 frames = 12 to 13 steps: volume %d", c.vol);
    make(0, 0, 'N', "3EF1EA12FF3E80EA14FF7618FD");
    start(); run(6);
    gb_apu_chan(0, &c);
    CHECK(c.on && c.vol >= 8 && c.vol <= 10, "a machine that is halted for a whole frame keeps the sequencer going, 6 frames = 51 steps = 6 envelope ticks: volume %d", c.vol);
    /* The Peanut-GB divider runs too fast during HALT, so the sound unit gets the steps of one frame. A length of 64 ends in frame 15, not 14. */
    make(0, 0, 'N', "3EF0EA12FF3E00EA11FF3EC0EA14FF1100031B7AB320FB7618F5");
    start(); run(14);
    gb_apu_chan(0, &c); CHECK(c.on, "a note of length 64 still sounds after 14 frames (120 steps of 127)");
    run(2);
    gb_apu_chan(0, &c); CHECK(!c.on, "and is over after 16 frames (137 steps)");
}
static const uint8_t *ranged_src;
static uint32_t ranged_len, ranged_calls, ranged_biggest;
int tc_data_read(const char *name, int off, uint8_t *dst, int len) {
    if (name[0] || !ranged_src || off < 0) return -1;
    if ((uint32_t)off >= ranged_len) return 0;
    uint32_t n = ranged_len - (uint32_t)off < (uint32_t)len ? ranged_len - (uint32_t)off : (uint32_t)len;
    ranged_calls++;
    if (n > ranged_biggest) ranged_biggest = n;
    memcpy(dst, ranged_src + off, n);
    return (int)n;
}
static uint32_t picture_hash(void) {
    const uint8_t *p = gb_screen();
    uint32_t h = 2166136261u;
    for (int i = 0; i < GB_H * 40; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}
static void test_ranged_cart(void) {
    make(0, 0, 'R', "3E91E0403E55EA00C018FE");
    static uint8_t cart[GP_HDR + ROM_BYTES];
    cart[0] = 1; cart[4] = (uint8_t)(ROM_BYTES & 255); cart[5] = (uint8_t)(ROM_BYTES >> 8); cart[6] = (uint8_t)(ROM_BYTES >> 16);
    memcpy(cart + GP_HDR, rom, ROM_BYTES);
    start();
    run(30);
    uint32_t handed = picture_hash();
    ranged_src = cart; ranged_len = sizeof cart; ranged_calls = ranged_biggest = 0;
    int r = gp_start((int)sizeof cart);
    CHECK(r == 0, "a ranged cart starts: %s", gp_error() ? gp_error() : "-");
    CHECK(ranged_biggest == 65536 && ranged_calls == 3, "the body is read in pieces of 64 KB (%u reads, the largest %u bytes)", ranged_calls, ranged_biggest);
    gp_update(none, press_a);
    run(30);
    CHECK(picture_hash() == handed, "the picture of a ranged cart is the picture of a handed one");
    ranged_src = NULL;
    CHECK(gp_start((int)sizeof cart) == -1 && gp_error() && strstr(gp_error(), "cannot be read"), "a body that cannot be read refuses the cart");
}

int main(void) {
    test_ranged_cart();
    test_screen();
    test_program_skip(); test_save(); test_sound_hooks();
    printf("test_gb: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
