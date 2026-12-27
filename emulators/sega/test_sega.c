#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "sega_prog.h"
#include "sega_screen.h"
#include "tc.h"

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint8_t rom[SG_ROM_MAX];
static const uint8_t none[10], press_a[5] = { 0, 0, 0, 0, 1 };
static char text[256];
static int text_n;
static void put(int c) { if (text_n < 255) text[text_n++] = (char)c; }

static uint32_t make_rom(int banks, const uint8_t *code, int len) {
    memset(rom, 0, sizeof rom);
    for (int b = 0; b < banks; b++) rom[b * 0x4000 + 0x3FFF] = (uint8_t)b;
    memcpy(rom, code, (size_t)len);
    return (uint32_t)banks * 0x4000;
}
static const uint8_t *run_text(int frames) { memset(text, 0, sizeof text); text_n = 0; sg_debug_putc = put; for (int i = 0; i < frames; i++) sg_frame(0, 1); sg_debug_putc = 0; return (const uint8_t *)text; }

static void test_mappers(void) {
    static const uint8_t SEGA[] = {
        0x3E, 5, 0x32, 0xFF, 0xFF, 0x3A, 0xFF, 0xBF, 0xD3, 0xFD,
        0x3E, 6, 0x32, 0xFE, 0xFF, 0x3A, 0xFF, 0x7F, 0xD3, 0xFD,
        0x3E, 7, 0x32, 0xFD, 0xFF, 0x3A, 0xFF, 0x3F, 0xD3, 0xFD,       /* slot 0 = 7: the first 1 KB stays mapped, so this code keeps running */
        0x3E, 9, 0x32, 0xFF, 0xFF, 0x3A, 0xFF, 0xBF, 0xD3, 0xFD,
        0x3E, 8, 0x32, 0xFC, 0xFF, 0x3E, 0x42, 0x32, 0xFF, 0xBF, 0x3A, 0xFF, 0xBF, 0xD3, 0xFD,
        0x3E, 12, 0x32, 0xFC, 0xFF, 0x3A, 0xFF, 0xBF, 0xD3, 0xFD,
        0x3E, 0, 0x32, 0xFC, 0xFF, 0x3A, 0xFF, 0xBF, 0xD3, 0xFD,
        0x18, 0xFE };
    static const uint8_t WANT[] = { 5, 6, 7, 1, 0x42, 0, 1 };
    CHECK(sg_load(rom, make_rom(8, SEGA, sizeof SEGA), SG_SMS, 0) == 0, "loads");
    const uint8_t *t = run_text(2);
    CHECK(text_n == 7 && !memcmp(t, WANT, 7), "the Sega mapper: %d bytes %d %d %d %d %d %d %d", text_n, t[0], t[1], t[2], t[3], t[4], t[5], t[6]);
    uint32_t n;
    CHECK(sg_sram(&n)[0x3FFF] == 0x42 && n == SG_SRAM && sg_sram_dirty() && !sg_sram_dirty(), "the RAM of the cartridge is reported");
    static const uint8_t CODEM[] = {
        0x3E, 3, 0x32, 0x00, 0x80, 0x3A, 0xFF, 0xBF, 0xD3, 0xFD,
        0x3E, 2, 0x32, 0x00, 0x40, 0x3A, 0xFF, 0x7F, 0xD3, 0xFD,
        0x3E, 1, 0x32, 0xFF, 0xFF, 0x3A, 0xFF, 0xBF, 0xD3, 0xFD,
        0x18, 0xFE };
    const uint32_t len = make_rom(4, CODEM, sizeof CODEM);
    rom[0x7FE6] = 0x34; rom[0x7FE7] = 0x12; rom[0x7FE8] = 0xCC; rom[0x7FE9] = 0xED;
    sg_load(rom, len, SG_GG, 0);
    t = run_text(2);
    CHECK(text_n == 3 && t[0] == 3 && t[1] == 2 && t[2] == 3, "the Codemasters mapper: %d %d %d", t[0], t[1], t[2]);
    CHECK(sg_load(rom, 100, SG_SMS, 0) == -1 && sg_error(), "a file of 100 bytes is refused");
}
static void vreg(int r, int v) { vdp_ctrl((uint8_t)v, 0); vdp_ctrl((uint8_t)(0x80 | r), 0); }
static void vaddr(int a, int code) { vdp_ctrl((uint8_t)a, 0); vdp_ctrl((uint8_t)(a >> 8 | code << 6), 0); }
static void vfill(int a, const uint8_t *p, int n) { vaddr(a, 1); for (int i = 0; i < n; i++) vdp_data(p[i]); }
static void color(int i, int v) { vaddr(i, 3); vdp_data((uint8_t)v); }
static void solid(int tile, int c) { uint8_t t[32]; for (int i = 0; i < 32; i++) t[i] = c >> (i & 3) & 1 ? 0xFF : 0; vfill(tile * 32, t, 32); }
static void sprite(int i, int x, int y, int tile) { uint8_t b[2] = { (uint8_t)x, (uint8_t)tile }; uint8_t yy = (uint8_t)(y - 1); vfill(0x3F00 + i, &yy, 1); vfill(0x3F80 + i * 2, b, 2); }
static void mode4_on(void) {
    static const uint8_t end = 0xD0;
    make_rom(2, (const uint8_t[]){ 0x18, 0xFE }, 2); sg_load(rom, 0x8000, SG_SMS, 0);
    vreg(0, 0x04); vreg(1, 0x40); vreg(2, 0xFF); vreg(5, 0xFF); vreg(6, 0xFB); vreg(7, 0); vreg(8, 0); vreg(9, 0); vreg(10, 0xFF);
    color(1, 0x3F); color(16 + 2, 0x3F); color(16 + 3, 0x15);
    vfill(0x3F00, &end, 1);
}
static int px(int x, int y) { return sg_tone(x, y); }
static void frame(void) { for (int l = 0; l < 262; l++) { const int due = vdp_line(l, 262, 1); if (due >= 0) vdp_due(); } }
static void test_mode4(void) {
    mode4_on();
    solid(1, 1);
    static const uint8_t cell[2] = { 1, 0 };
    vfill(0x3800 + 64 * 3 + 2 * 5, cell, 2);
    frame();
    CHECK(px(40, 24) == 127 && px(47, 31) == 127 && px(39, 24) == 0 && px(48, 24) == 0 && px(40, 32) == 0, "a tile at its place");
    vreg(8, 13); vreg(9, 4); frame();
    CHECK(px(53, 20) == 127 && px(60, 27) == 127 && px(52, 20) == 0 && px(61, 20) == 0 && px(53, 28) == 0, "scrolled by 13 to the right and 4 up");
    vreg(0, 0x44); vfill(0x3800 + 2 * 5, cell, 2); vreg(9, 0); frame();
    CHECK(px(40, 0) == 127 && px(53, 24) == 127, "the two top rows do not scroll when the bit is set");
    vreg(0, 0x04); vreg(8, 0);
    for (int l = 0; l < 262; l++) { if (l == 28) { vdp_ctrl(8, l * 228 - 100); vdp_ctrl(0x88, l * 228 - 90); } const int due = vdp_line(l, 262, 1); if (due >= 0) vdp_due(); }
    CHECK(px(40, 27) == 127 && px(40, 28) == 0 && px(48, 28) == 127, "scrolling by line");
}
static void test_sprites(void) {
    mode4_on();
    solid(2, 2); solid(3, 3);
    static const uint8_t end = 0xD0;
    for (int i = 0; i < 9; i++) sprite(i, 10 + i * 20, 50, 2);
    vfill(0x3F00 + 9, &end, 1);
    vdp_status(0); frame();
    CHECK((px(10, 50) & 0x80) && (px(150, 57) & 127) == 127 && px(170, 50) == 0, "eight sprites on a line, the ninth is not drawn");
    int s = vdp_status(0);
    CHECK((s & 0xE0) == 0xC0, "the ninth sprite sets the overflow flag, no collision: %02X", s);
    sprite(1, 14, 54, 3); vfill(0x3F00 + 2, &end, 1); frame();
    s = vdp_status(0x7FFFFFFF);
    CHECK((s & 0x60) == 0x20 && (px(15, 55) & 127) == 127 && (px(20, 60) & 127) == 42, "two sprites meet: the flag, the first is on top: %02X", s);
    static const uint8_t front[2] = { 1, 0x10 };
    solid(1, 1); vfill(0x3800 + 64 * 6 + 2, front, 2); vfill(0x3F00 + 1, &end, 1); frame();
    CHECK(px(12, 51) == 127 && !(px(12, 51) & 0x80) && (px(17, 51) & 0x80), "a tile with priority is in front of the sprite");
}
static void test_colors(void) {
    mode4_on(); vreg(7, 5); color(0, 0x3F);
    for (int l = 0; l < 262; l++) { if (l == 100) color(0, 0); const int due = vdp_line(l, 262, 1); if (due >= 0) vdp_due(); }
    CHECK(px(9, 99) == 127 && px(9, 100) == 0 && vdp_new_picture(), "a color changed at line 100: %d %d", px(9, 99), px(9, 100));
    color(0, 0x3F); frame();
    CHECK(px(9, 100) == 127 && vdp_new_picture(), "and changed back before the next frame");
    frame();
    CHECK(px(9, 100) == 127 && !vdp_new_picture(), "the same frame again is not drawn");
    vreg(8, 1); frame();
    CHECK(vdp_new_picture(), "a scroll makes a new picture");
}
static void test_interrupts(void) {
    mode4_on(); vreg(0, 0x14); vreg(10, 9); vreg(1, 0x60);
    vdp_status(0); frame();
    int n = 0, at_frame = -1;
    for (int l = 0; l < 262; l++) {
        const int due = vdp_line(l, 262, 0);
        if (due >= 0) vdp_due();
        if (vdp_irq) { if (vdp_status(l * 228 + 100) & 0x80) at_frame = l; else n++; }
    }
    CHECK(n == 19 && at_frame == 193, "a line interrupt every 10 lines (%d) and the frame interrupt on line 193 (%d)", n, at_frame);
    CHECK(vdp_vcount(0xDA) == 0xDA && vdp_vcount(0xDB) == 0xD5 && vdp_vcount(261) == 0xFF, "the V counter jumps back at DA");
}
static void test_tms(void) {
    make_rom(2, (const uint8_t[]){ 0x18, 0xFE }, 2); sg_load(rom, 0x8000, SG_1000, 0);
    static const uint8_t R[8] = { 0, 0x40, 0x0E, 0x80, 0, 0x76, 3, 0x01 };        /* Graphics I. VRAM addresses (hex): names 3800, colors 2000, patterns 0, sprites 3B00 and 1800. */
    for (int i = 0; i < 8; i++) vreg(i, R[i]);
    static const uint8_t pat[8] = { 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0 }, col = 0xF4, ch = 1, end = 0xD0;
    vfill(8, pat, 8); vfill(0x2000, &col, 1); vfill(0x3800 + 33, &ch, 1); vfill(0x3B00, &end, 1);
    frame();
    CHECK(px(8, 8) == TMS_LUM[15] && px(12, 8) == TMS_LUM[4], "Graphics I: ink %d paper %d", px(8, 8), px(12, 8));
    for (int i = 0; i < 5; i++) { const uint8_t s[4] = { 99, (uint8_t)(i * 30), 0, 15 }; vfill(0x3B00 + i * 4, s, 4); }
    vfill(0x3B00 + 20, &end, 1); vfill(0x1800, pat, 8); vdp_status(0); frame();
    CHECK((px(90, 100) & 0x80) && !(px(120, 100) & 0x80) && (vdp_status(0) & 0x5F) == 0x44, "four sprites on a line, the number of the fifth in the status");
}
static void test_psg(void) {
    psg_reset(SG_SMS);
    psg_rate(228 * 262 * 60 / 25 * 256 / (22050 / 25));
    psg_write(0x8E, 0); psg_write(0x0F, 0); psg_write(0x90, 0);
    int rises = 0, n = 0, last = 0, peak = 0;
    for (int f = 0; f < 60; f++) {
        const int16_t *s;
        const int k = psg_end_frame(228 * 262, 228 * 262, &s);
        for (int i = 0; i < k; i++) { if (s[i] > 0 && last <= 0) rises++; if (s[i]) last = s[i]; if (f > 10 && s[i] > peak) peak = s[i]; }
        n += k;
    }
    CHECK(n >= 22040 && n <= 22060, "a second is %d samples", n);
    CHECK(rises >= 438 && rises <= 444, "tone 0FE is 440 Hz: %d", rises);
    CHECK(peak > 3500 && peak < 4500, "its level: %d", peak);
}
static void test_ring(int block, int ups) {
    tc_set_fps(60);
    sp_sound_reset(60);
    static int16_t out[2048];
    uint32_t before = 0;
    double due = 0;
    int longest = 0, shortest = 9999;
    for (int f = 0; f < ups * 20; f++) {
        sg_frame(0, 0); sp_sound();
        const int16_t *s; const int k = sg_sound(&s);
        if (f > ups * 15) { if (k > longest) longest = k; if (k < shortest) shortest = k; }
        for (due += 22050.0 / ups; due >= block; due -= block) tc_audio_render(out, block);
        if (f == ups * 10) before = tc_pcm_underruns();
    }
    CHECK(tc_pcm_underruns() == before, "blocks of %d, %d frames a second: %u gaps in 10 s", block, ups, tc_pcm_underruns() - before);
    CHECK(longest - shortest <= longest / 40 + 2, "blocks of %d, %d frames a second: a frame is %d to %d samples", block, ups, shortest, longest);
}
static void test_late(void) {
    tc_set_fps(60);
    sp_sound_reset(60);
    static int16_t out[88];
    uint32_t before = 0;
    double heard = 0;
    int done = 0;
    for (int ms = 0; ms < 20000; ms++) {
        if (ms % 500 >= 26) while (done * 50 < ms * 3) { sp_pump(); sg_frame(0, 0); sp_sound(); done++; }
        for (; heard + 88 / 22.05 <= ms; heard += 88 / 22.05) tc_audio_render(out, 88);
        if (ms == 5000) before = tc_pcm_underruns();
    }
    CHECK(tc_pcm_underruns() == before, "late updates: %u gaps in 15 s", tc_pcm_underruns() - before);
}
static uint8_t ranged[SP_BODY_MAX];
static int ranged_n;
int tc_data_read(const char *name, int off, uint8_t *dst, int len) {
    if (name[0] || off < 0) return -1;
    if (off >= ranged_n) return 0;
    if (len > ranged_n - off) len = ranged_n - off;
    memcpy(dst, ranged + off, (size_t)len);
    return len;
}
static int body(uint8_t *b, uint32_t len, int kind, const char *notes) {
    memset(b, 0, SP_HDR);
    b[0] = 1; b[2] = (uint8_t)kind;
    for (int i = 0; i < 4; i++) b[4 + i] = (uint8_t)(len >> i * 8);
    b[12] = (uint8_t)strlen(notes);
    memcpy(b + SP_HDR, rom, len); memcpy(b + SP_HDR + len, notes, strlen(notes));
    return (int)(SP_HDR + len + strlen(notes));
}
static void test_program(void) {
    static const uint8_t SAVE[] = { 0x3E, 8, 0x32, 0xFC, 0xFF, 0x3E, 0x42, 0x32, 0x34, 0x92, 0x18, 0xFE };
    uint32_t len = make_rom(4, SAVE, sizeof SAVE);
    ranged_n = body(ranged, len, SG_SMS, "notices\n");
    memcpy(sp_buffer(ranged_n), ranged, (size_t)ranged_n);
    CHECK(sp_start(ranged_n) == 0 && sp_notes_open(), "a cart with notices starts with them: %s", sp_error() ? sp_error() : "-");
    sp_update(none, press_a);
    CHECK(!sp_notes_open(), "A closes them");
    for (int i = 0; i < 70; i++) { sp_update(none, none); sp_draw(); }
    uint8_t s[4], v;
    tc_save_get(0, s, 4); tc_save_get(8 + 0x1234, &v, 1);
    CHECK(!memcmp(s, "SEG1", 4) && v == 0x42, "the battery RAM is in the save area after a second: %02X", v);
    static const uint8_t LOAD[] = { 0x18, 0xFE };
    rom[0] = 0; (void)LOAD;
    CHECK(sp_start(ranged_n) == 0, "the same body as a ranged cart");
    uint32_t n;
    CHECK(sg_sram(&n)[0x1234] == 0x42, "the RAM of the last session is there");
    static const uint8_t bad[20] = { 9 };
    memcpy(sp_buffer(20), bad, 20);
    CHECK(sp_start(20) == -1 && sp_error(), "a wrong header is refused");
    CHECK(sp_file(3) == -1 && sp_file(SG_1000) == 0, "three kinds of files");
}
static void test_screen(void) {
    static const struct { int w, h, kind, px, py, dw, dh; } S[] = {
        { 400, 240, SG_SMS, 72, 24, 256, 192 }, { 400, 300, SG_SMS, 8, 6, 384, 288 }, { 384, 168, SG_SMS, 64, 0, 256, 168 },
        { 400, 240, SG_GG, 80, 12, 240, 216 }, { 400, 300, SG_GG, 40, 6, 320, 288 }, { 384, 168, SG_GG, 112, 12, 160, 144 } };
    static uint8_t shot[480 / 8 * 320];
    for (unsigned k = 0; k < sizeof S / sizeof *S; k++) {
        for (int i = 0; i < TC_CATALOG_COUNT; i++) if (tc_catalog[i].w == S[k].w && tc_catalog[i].h == S[k].h) { tc_board_set(&tc_catalog[i]); break; }
        make_rom(2, (const uint8_t[]){ 0x18, 0xFE }, 2);
        sg_load(rom, 0x8000, S[k].kind, 0);
        ss_open();
        memset(sg_pixels, PX_TONE + 127, SG_W * SG_H);
        ss_picture(); ss_draw(0); tc_present(shot);
        int x0 = 9999, y0 = 9999, x1 = -1, y1 = -1;
        for (int y = 0; y < S[k].h; y++) for (int x = 0; x < S[k].w; x++) if (!(shot[y * tc_phys_stride() + x / 8] >> (7 - x % 8) & 1)) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
        CHECK(x0 == S[k].px && y0 == S[k].py && x1 - x0 + 1 == S[k].dw && y1 - y0 + 1 == S[k].dh, "%dx%d machine %d: the picture is %dx%d at %d,%d", S[k].w, S[k].h, S[k].kind, x1 - x0 + 1, y1 - y0 + 1, x0, y0);
    }
    make_rom(2, (const uint8_t[]){ 0x18, 0xFE }, 2); sg_load(rom, 0x8000, SG_SMS, 0); ss_open();
    memset(sg_pixels, PX_TONE + 10, SG_W * SG_H); sg_pixels[100 * SG_W + 100] = PX_TONE + 5; vdp_sprites[100][3] = 1u << 4; ss_picture();
    CHECK(px(99, 100) == 127 && px(100, 99) == 127 && px(99, 99) == 10 && px(100, 100) == (0x80 | 5), "the contour");
    memset(sg_pixels, PX_TONE + 120, SG_W * SG_H); sg_pixels[100 * SG_W + 100] = PX_TONE + 5; ss_picture();
    CHECK(px(99, 100) == 120, "no contour where the tones differ");
}
int main(void) {
    test_mappers(); test_mode4(); test_sprites(); test_colors(); test_interrupts(); test_tms(); test_psg();
    make_rom(2, (const uint8_t[]){ 0x18, 0xFE }, 2); sg_load(rom, 0x8000, SG_SMS, 0);
    test_ring(88, 60); test_ring(940, 60); test_ring(88, 45); test_late();
    test_program(); test_screen();
    printf("test_sega: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
