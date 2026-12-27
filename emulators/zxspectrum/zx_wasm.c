#include "zx_prog.h"
#include "zx_keys.h"
#include "zx_notes.h"
#include "plat.h"
#include "../nocart.h"


extern const uint8_t *const zx_rom;               /* The build generates zx_rom.c from the fetched ROM (tools/zx_build.py --rom-c). Without the ROM, the build uses zx_rom_none.c. */
extern const char zx_rom_notes[];
extern const int zx_rom_notes_len;

enum { X0 = 72, Y0 = 24, TEXT_Y = 4, REDRAW = 10 };       /* REDRAW counts draw calls. A still screen is redrawn because the player can change its picture mode. */
static int redraw = 1, still_draws;
static uint8_t buttons[9], nav[5];
static int osk_was, notes_was;

#ifdef __wasm__
#define EXPORT(n) TC_EXPORT(n)
#else
#define EXPORT(n)
#endif

static void hint_keys(int osk_open) {
    const char *const PLAY[] = { "a", hint_label(HL_FIRE), "x", hint_label(HL_KEY1), "y", hint_label(HL_KEY2), "select", hint_label(HL_KEYBOARD) };
    const char *const KEYS[] = { "a", hint_label(HL_PRESS), "select", hint_label(HL_CLOSE) };
    if (osk_open) p_hints(KEYS, 4); else p_hints(PLAY, 8);
}
static void show_game(void) { hint_keys(0); redraw = 1; if (zp_loaded() && !zp_error()) p_cls_all(1); }
static void hint_notes(void) { const char *const N[] = { "ud", hint_label(HL_SCROLL), "a", hint_label(HL_PLAY) }; p_hints(N, 4); }
static void hint_none(void) { const char *const H[] = { "b", hint_label(HL_BACK) }; p_hints(H, 2); }
static void nocart_text(const char *s, int x, int y) { p_text(s, x, y, 1); }
EXPORT("init") void init(void) { zp_set_rom(zx_rom, zx_rom_notes, zx_rom_notes_len); p_set_fps(60); p_cls(0); hint_none(); }
EXPORT("cart_file") int cart_file(int kind) {      /* kind is the index in the list of opened file types "tap z80 sna" (pack.sh). */
    static const int KIND[3] = { ZP_TAP, ZP_Z80, ZP_SNA };
    if (kind < 0 || kind > 2) return 1;
    zp_file(KIND[kind]);
    return 0;
}
EXPORT("cart_buffer") uint8_t *cart_buffer(int len) { return zp_buffer(len); }
EXPORT("cart_start") int cart_start(int len) {
    int r = zp_start(len);
    notes_was = zp_notes_open();
    if (notes_was) hint_notes(); else show_game();
    return r;
}
EXPORT("update") void update(void) {
    if (!zp_loaded() || zp_error()) { if (p_btnp(5)) nocart_leave(); return; }
    int notes = zp_notes_open();
    if (notes_was && !notes) show_game();
    notes_was = notes;
    for (int i = 0; i < 9; i++) buttons[i] = (uint8_t)p_btn(i);
    for (int i = 0; i < 4; i++) nav[i] = (uint8_t)p_btnp(i);
    nav[4] = (uint8_t)p_btnp(4);
    int osk = p_btnp(9);
    if (osk) { redraw = 1; hint_keys(!zk_osk_open()); }
    zp_update(buttons, nav, osk);
    if (zk_osk_open() || osk_was) redraw = 1;
    osk_was = zk_osk_open();
    int hz = zx_beeper_hz();
    if (hz) p_tone(hz, 20);
}
static void notes_draw(void) {
    if (!zn_changed()) return;
    char line[ZN_LINE_MAX + 1];
    p_cls(0);
    for (int r = 0; r < ZN_ROWS && zn_row(r, line); r++) p_text(line, 4, 4 + r * 17, 1);
    if (zn_first_page()) p_text(NOTES_MORE[nocart_lang()], 4, 4 + (ZN_ROWS - 1) * 17, 1);
}
EXPORT("draw") void draw(void) {
    if (zp_error() || !zp_loaded()) { p_cls(0); if (zp_error()) p_text(zp_error(), 8, TEXT_Y, 1); else nocart_draw(nocart_text, "ZX Spectrum", 8, TEXT_Y, 14); return; }
    if (zp_notes_open()) { notes_draw(); return; }
    if (!zp_draw_now() && !redraw) return;
    if (zx.scr_dirty || redraw || ++still_draws >= REDRAW) {
        zx_render(0);
        if (redraw) p_cls(1);                 /* the keyboard covers a part of the margin */
        p_color(1);
        p_blit_pal4(zx_fb, ZX_SCR_W, ZX_SCR_H, X0, Y0, zx_pal);
        if (p_realcolors()) { zx_render(1); p_colors4(zx_fb, ZX_SCR_W, ZX_SCR_H, X0, Y0, zx_colors); }
        redraw = 0; still_draws = 0;
        if (zk_osk_open()) osk_draw();
    }
}
