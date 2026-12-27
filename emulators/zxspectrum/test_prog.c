#include <stdio.h>
#include <string.h>
#include "zx_prog.h"
#include "zx_keys.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
enum { L, R, U, D, A, B, X, Y, START };
static uint8_t btn[9], nav[5];
static int key(int code) { return zx.keys[code / 5] >> (code % 5) & 1; }
static int start(int kind, const uint8_t *file, int n, const uint8_t *map) {
    uint8_t *b = zp_buffer(ZP_HDR + n);
    memset(b, 0, ZP_HDR);
    b[0] = 2; b[1] = (uint8_t)kind; b[2] = 1;
    memcpy(b + 4, map, 9);
    memcpy(b + ZP_HDR, file, (size_t)n);
    return zp_start(ZP_HDR + n);
}
static int ink_byte(int i) {
    int bits = 0;
    for (int p = 0; p < 8; p++) bits = bits << 1 | (zx_pal[4 * (zx_fb[4 * i + p / 2] >> (p & 1 ? 0 : 4) & 15)] < 96);
    return bits;
}
static void frame(void) { zp_update(btn, nav, 0); memset(nav, 0, sizeof nav); }
static uint8_t rom[ZX_ROM_SIZE];
int main(void) {
    CHECK(zp_start(ZP_HDR) == -1 && zp_error(), "a cart is refused while the program has no ROM");
    zp_set_rom(rom, "", 0);
    static const uint8_t map[9] = { 26, 25, 10, 5, 35, 30, 255, 255, 16 };   /* Keys: O, P, Q, A, SPACE, ENTER, none, none, 2. */
    static const uint8_t tap[] = { 3, 0, 0, 0, 0 };
    CHECK(zp_buffer(ZP_BODY_MAX + 1) == 0 && zp_buffer(100) != 0, "cart_buffer refuses a body that does not fit");
    CHECK(zp_start(10) == -1 && zp_error(), "a body shorter than the header is refused");
    CHECK(start(ZP_TAP, tap, sizeof tap, map) == 0 && zp_loaded(), "a tape cart starts");
    uint8_t *b = zp_buffer(0); b[0] = 3;
    CHECK(zp_start(ZP_HDR) == -1 && !zp_loaded(), "unknown header version refused");
    CHECK(start(ZP_SNA, tap, sizeof tap, map) == -1 && zp_error(), "a bad snapshot is an error");
    memcpy(zp_buffer(sizeof tap), tap, sizeof tap);
    zp_file(ZP_TAP);
    CHECK(zp_start(sizeof tap) == 0 && zp_loaded(), "a raw .tap starts");
    memset(btn, 0, sizeof btn); btn[L] = 1; frame();
    CHECK(key(26), "a raw file has the default keys: LEFT is O");
    memcpy(zp_buffer(sizeof tap), tap, sizeof tap);
    zp_file(ZP_SNA);
    CHECK(zp_start(sizeof tap) == -1 && zp_error(), "a raw .sna that is not a snapshot is an error");
    CHECK(zp_start(sizeof tap) == -1 && zp_error(), "the body after a raw file is read as a cart again (its header is wrong)");
    zp_file(3);
    CHECK(zp_start(sizeof tap) == -1, "an unknown file kind is refused");
    zp_set_rom(rom, "ROM notice\n", 11);
    memcpy(zp_buffer(sizeof tap), tap, sizeof tap);
    zp_file(ZP_TAP);
    CHECK(zp_start(sizeof tap) == 0 && zp_notes_open(), "the program's notices open first, also for a raw file");
    zp_set_rom(rom, "", 0);

    start(ZP_TAP, tap, sizeof tap, map);
    btn[L] = 1; btn[A] = 1; frame();
    CHECK(key(26) && key(35) && !key(25), "LEFT is O, A is SPACE");
    CHECK(zx.kemp == 0x12, "LEFT and A are Kempston left and fire: %02X", zx.kemp);
    memset(btn, 0, sizeof btn); btn[START] = 1; btn[X] = 1; frame();
    CHECK(key(16) && !key(35), "START is key 2; X has no key");
    memset(btn, 0, sizeof btn); frame();
    CHECK(!key(16) && zx.kemp == 0, "released");

    start(ZP_TAP, tap, sizeof tap, map);
    int j_first = -1, j_last = -1, enter_first = -1, sym_p = 0;
    for (int f = 1; f <= 200; f++) {
        frame();
        if (key(33)) { if (j_first < 0) j_first = f; j_last = f; }
        if (key(30) && enter_first < 0) enter_first = f;
        if (key(36) && key(25)) sym_p++;
    }
    CHECK(j_first == 40 && j_last == 47 && sym_p == 16 && enter_first == 82, "LOAD script: J at %d..%d, SYMBOL+P frames %d, ENTER at %d", j_first, j_last, sym_p, enter_first);

    uint8_t snap[27 + 49152] = { 0 };
    CHECK(start(ZP_SNA, snap, sizeof snap, map) == 0, "snapshot cart starts");
    zp_update(btn, nav, 1);
    CHECK(zk_osk_open() && zk_osk_x() == 0 && zk_osk_y() == 0 && zk_osk_code(0, 0) == 15, "keyboard open on key 1");
    nav[1] = 1; nav[3] = 1; frame();
    CHECK(zk_osk_x() == 1 && zk_osk_y() == 1 && zk_osk_code(1, 1) == 11, "cursor moves to W");
    nav[4] = 1; frame();
    int held = 0;
    for (int f = 0; f < 8; f++) { if (key(11)) held++; frame(); }
    CHECK(held == 5, "A holds the key for 5 frames, got %d", held);
    nav[2] = 1; nav[2] = 1; frame();
    nav[2] = 1; frame();
    CHECK(zk_osk_y() == 3, "UP from the top row wraps to the bottom row, got %d", zk_osk_y());
    while (zk_osk_y() != 3 || zk_osk_x() != 0) { nav[zk_osk_y() != 3 ? 3 : 0] = 1; frame(); }
    nav[4] = 1; frame();
    CHECK(key(0) && zk_osk_latched(0), "CAPS SHIFT latched");
    nav[1] = 1; frame(); nav[4] = 1; frame();
    CHECK(key(0) && key(1) && !zk_osk_latched(0), "the next key goes with CAPS SHIFT, the latch is released");
    for (int f = 0; f < 8; f++) frame();
    CHECK(!key(0) && !key(1), "released");
    zp_update(btn, nav, 1);
    CHECK(!zk_osk_open(), "SELECT closes it");
    memset(btn, 0, sizeof btn); btn[U] = 1; frame();
    CHECK(key(10), "buttons work again");

    /* screen: the brighter color of a cell is the console's ink */
    start(ZP_SNA, snap, sizeof snap, map);
    zx.mem[0x4000] = 0xF0; zx.mem[0x5800] = 0x38;
    zx.mem[0x4001] = 0xF0; zx.mem[0x5801] = 0x07;
    zx.mem[0x4002] = 0xF0; zx.mem[0x5802] = 0x00 | 0x80 | 0x07;
    zx.mem[0x4003] = 0xF0; zx.mem[0x5803] = 0x11;
    zx_render(0);
    CHECK(ink_byte(0) == 0x0F, "black ink on white paper: set pixels are paper, got %02X", ink_byte(0));
    CHECK(ink_byte(1) == 0xF0, "white ink on black paper: set pixels are ink, got %02X", ink_byte(1));
    CHECK(ink_byte(2) == 0xF0, "flash phase 0 shows the attribute as is");
    CHECK(ink_byte(3) == 0x0F, "blue ink on red paper: the paper is brighter, set pixels are paper, got %02X", ink_byte(3));
    zx.flash = 1; zx_render(0);
    CHECK(ink_byte(2) == 0x0F, "flash phase 1 swaps ink and paper, got %02X", ink_byte(2));
    CHECK(zx_fb[4 * 3] == 0x11 && zx_fb[4 * 3 + 2] == (8 | 2) * 0x11, "blue on red: set pixels are blue (the darker), unset ones red with the ink bit, got %02X %02X", zx_fb[4 * 3], zx_fb[4 * 3 + 2]);
    {
        static char text[2000];
        int tn = 0;
        for (int i = 0; i < 30; i++) tn += snprintf(text + tn, sizeof text - (size_t)tn, "line %d\n", i);
        uint8_t *nb = zp_buffer(ZP_HDR + (int)sizeof snap + tn);
        memset(nb, 0, ZP_HDR);
        nb[0] = 2; nb[1] = ZP_SNA; memcpy(nb + 4, map, 9); nb[14] = (uint8_t)(tn & 255); nb[15] = (uint8_t)(tn >> 8);
        memcpy(nb + ZP_HDR, snap, sizeof snap);
        memcpy(nb + ZP_HDR + sizeof snap, text, (size_t)tn);
        CHECK(zp_start(ZP_HDR + (int)sizeof snap + tn) == 0 && zp_notes_open(), "a cart with notices opens them");
        int t0 = cpu.t;
        memset(btn, 0, sizeof btn); frame(); frame();
        CHECK(cpu.t == t0 && zp_notes_open(), "the machine does not run while the notices are open");
        nav[3] = 1; frame(); nav[4] = 1; frame();
        CHECK(!zp_notes_open(), "A closes the notices");
        frame();
        CHECK(cpu.t != t0, "the machine runs after the notices");
        nb[15] = 0xFF; CHECK(zp_start(ZP_HDR + (int)sizeof snap + tn) == -1, "a notices length beyond the body is refused");
    }
    start(ZP_TAP, tap, sizeof tap, map);
    int made = 0, gap = 0, worst = 0;
    for (int i = 0; i < 10; i++) { frame(); made += zp_draw_now(); }
    CHECK(made == 10, "on time: every draw is made (%d of 10)", made);
    frame(); frame(); zp_draw_now();
    made = 0;
    for (int i = 0; i < 12; i++) { frame(); int m = zp_draw_now(); made += m; gap = m ? 0 : gap + 1; if (gap > worst) worst = gap; }
    CHECK(made >= 5 && made <= 7 && worst == 1, "late: every second draw is made (%d of 12, longest gap %d)", made, worst);
    made = 0;
    for (int i = 0; i < 6; i++) { frame(); made += zp_draw_now(); }
    CHECK(made == 6, "on time again: every draw is made (%d of 6)", made);
    printf(fails ? "test_prog: %d FAILED\n" : "test_prog: all passed\n", fails);
    return fails != 0;
}
