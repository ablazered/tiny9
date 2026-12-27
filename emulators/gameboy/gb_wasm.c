#include "gb_prog.h"
#include "gb_core.h"
#include "gb_notes.h"
#include "plat.h"
#include "../nocart.h"

static int notes_was;
static uint8_t buttons[10], nav[5];

static void hint_play(void) { const char *const H[] = { "start", hint_label(HL_START), "select", hint_label(HL_SELECT) }; p_hints(H, 4); }
static void show_game(void) { hint_play(); if (gp_loaded()) p_cls_all(1); }
static void hint_notes(void) { const char *const N[] = { "ud", hint_label(HL_SCROLL), "a", hint_label(HL_PLAY) }; p_hints(N, 4); }
static void hint_none(void) { const char *const H[] = { "b", hint_label(HL_BACK) }; p_hints(H, 2); }
static void nocart_text(const char *s, int x, int y) { p_text(s, x, y, 1); }
TC_EXPORT("init") void init(void) { p_set_fps(60); p_cls(0); hint_none(); }
TC_EXPORT("cart_file") int cart_file(int kind) { gp_file(); return kind < 0 || kind > 1; }
TC_EXPORT("cart_buffer") uint8_t *cart_buffer(int len) { return gp_buffer(len); }
TC_EXPORT("cart_start") int cart_start(int len) {
    int r = gp_start(len);
    notes_was = gp_notes_open();
    if (notes_was) hint_notes(); else show_game();
    return r;
}
TC_EXPORT("update") void update(void) {
    if (!gp_loaded()) { if (p_btnp(5)) nocart_leave(); return; }
    int notes = gp_notes_open();
    if (notes_was && !notes) show_game();
    notes_was = notes;
    for (int i = 0; i < 10; i++) buttons[i] = (uint8_t)p_btn(i);
    for (int i = 0; i < 5; i++) nav[i] = (uint8_t)p_btnp(i);
    gp_update(buttons, nav);
}
static void notes_draw(void) {
    if (!gn_changed()) return;
    char line[GN_LINE_MAX + 1];
    const int step = height() / GN_ROWS > 17 ? 17 : height() / GN_ROWS, top = step < 17 ? 0 : 4;
    p_cls(0);
    for (int r = 0; r < GN_ROWS && gn_row(r, line); r++) p_text(line, 4, top + r * step, 1);
    if (gn_first_page()) p_text(NOTES_MORE[nocart_lang()], 4, top + (GN_ROWS - 1) * step, 1);
}
TC_EXPORT("draw") void draw(void) {
    if (!gp_loaded()) { p_cls(0); if (gp_error()) p_text(gp_error(), 8, 4, 1); else nocart_draw(nocart_text, "Game Boy", 8, 4, 14); return; }
    if (gp_notes_open()) { notes_draw(); return; }
    gp_drawn();
    p_blit_shades(gp_picture(0), GB_W, GB_H, (width() - GB_W) / 2, (height() - GB_H) / 2, gb_palette(), gp_threshold());
}
