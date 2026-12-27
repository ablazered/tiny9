#include "../common/notes.h"
#include "ngp_prog.h"
#include "plat.h"
#include "../nocart.h"

enum { NOTES_X = 4 };
static int notes_was;
static uint8_t buttons[10], nav[5];

static void text1(const char *s, int x, int y) { p_text(s, x, y, 1); }
TC_EXPORT("init") void init(void) { p_set_fps(60); p_cls(0); }
TC_EXPORT("cart_file") int cart_file(int kind) { np_file(); return kind < 0 || kind > 2; }
TC_EXPORT("cart_buffer") uint8_t *cart_buffer(int len) { return np_buffer(len); }
TC_EXPORT("cart_start") int cart_start(int len) { const int r = np_start(len); notes_was = np_notes_open(); return r; }
TC_EXPORT("update") void update(void) {
    if (!np_loaded()) { if (p_btnp(5)) nocart_leave(); return; }
    const int open = np_notes_open();
    if (notes_was && !open) p_cls(1);
    notes_was = open;
    for (int i = 0; i < 10; i++) buttons[i] = (uint8_t)(i == 6 || i == 7 || i == 9 ? 0 : p_btn(i));     /* p_btn is not called for X, Y and SELECT, so a phone does not show these buttons. */
    for (int i = 0; i < 5; i++) nav[i] = (uint8_t)p_btnp(i);
    np_update(buttons, nav);
}
static void notes_draw(void) {
    if (!nt_changed()) return;
    char line[NT_LINE_MAX + 1];
    const int step = p_height() / NT_ROWS > 17 ? 17 : p_height() / NT_ROWS;
    p_cls(0);
    for (int r = 0; r < NT_ROWS && nt_row(r, line); r++) text1(line, NOTES_X, 2 + r * step);
    if (nt_first_page()) text1(NOTES_MORE[nocart_lang()], NOTES_X, 2 + (NT_ROWS - 1) * step);
}
TC_EXPORT("draw") void draw(void) {
    if (!np_loaded()) { p_cls(0); if (np_error()) text1(np_error(), 8, 4); else nocart_draw(text1, "Neo Geo Pocket", 8, 4, 14); return; }
    if (np_notes_open()) { notes_draw(); return; }
    np_draw();
}
