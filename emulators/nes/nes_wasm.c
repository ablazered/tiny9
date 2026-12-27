#include "nes_prog.h"
#include "../common/notes.h"
#include "../common/plat.h"
#include "../nocart.h"

enum { NOTES_X = 4 };
static int notes_was;
static uint8_t buttons[10], nav[5];

static void hint_play(void) { const char *const H[] = { "start", hint_label(HL_START), "select", hint_label(HL_SELECT) }; p_hints(H, 4); }
static void show_game(void) { hint_play(); if (np_loaded()) p_cls_all(1); }
static void hint_notes(void) { const char *const N[] = { "ud", hint_label(HL_SCROLL), "a", hint_label(HL_PLAY) }; p_hints(N, 4); }
static void hint_none(void) { const char *const H[] = { "b", hint_label(HL_BACK) }; p_hints(H, 2); }
static void nocart_text(const char *s, int x, int y) { p_text(s, x, y, 1); }
TC_EXPORT("init") void init(void) { p_set_fps(60); p_cls(0); hint_none(); }
TC_EXPORT("cart_file") int cart_file(int kind) { np_file(); return kind != 0; }
TC_EXPORT("cart_buffer") uint8_t *cart_buffer(int len) { return np_buffer(len); }
TC_EXPORT("cart_start") int cart_start(int len) {
    int r = np_start(len);
    notes_was = np_notes_open();
    if (notes_was) hint_notes(); else show_game();
    return r;
}
TC_EXPORT("update") void update(void) {
    if (!np_loaded()) { if (p_btnp(5)) nocart_leave(); return; }
    int notes = np_notes_open();
    if (notes_was && !notes) show_game();
    notes_was = notes;
    for (int i = 0; i < 10; i++) buttons[i] = (uint8_t)p_btn(i);
    for (int i = 0; i < 5; i++) nav[i] = (uint8_t)p_btnp(i);
    np_update(buttons, nav);
}
static void notes_draw(void) {
    if (!nt_changed()) return;
    char line[NT_LINE_MAX + 1];
    p_cls(0);
    for (int r = 0; r < NT_ROWS && nt_row(r, line); r++) p_text(line, NOTES_X, 4 + r * 17, 1);
    if (nt_first_page()) p_text(NOTES_MORE[nocart_lang()], NOTES_X, 4 + (NT_ROWS - 1) * 17, 1);
}
TC_EXPORT("draw") void draw(void) {
    if (!np_loaded()) { p_cls(0); if (np_error()) p_text(np_error(), 8, 4, 1); else nocart_draw(nocart_text, "NES", 8, 4, 14); return; }
    if (np_notes_open()) { notes_draw(); return; }
    np_draw();
}
