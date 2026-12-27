/* The notices pages: author, source, license or permission text and the ROM's copyright sentence. */
#include "zx_notes.h"

enum { ROWS = ZN_ROWS };
static const char *text;
static int len, top, lines, open, dirty;

void zn_set(const char *t, int n) {
    text = t; len = n; top = 0; open = n > 0; dirty = 1; lines = 0;
    for (int i = 0; i < n; i++) if (t[i] == '\n') lines++;
    if (n > 0 && t[n - 1] != '\n') lines++;
}
int zn_open(void) { return open; }
static int first(void) { int n = 0, i = 0; while (i < len && n < ROWS - 2) { int e = i; while (e < len && text[e] != '\n') e++; if (e == i) break; n++; i = e + 1; } return n; }
int zn_first_page(void) { return top == 0 && lines > first(); }
void zn_update(const uint8_t *nav) {
    if (!open) return;
    int max_top = lines > ROWS ? lines - ROWS : 0;
    if (nav[3] && top == 0 && lines > first()) { top = first() + 1; if (top > max_top) top = max_top; dirty = 1; }
    else if (nav[3] && top < max_top) { top += ROWS - 1; if (top > max_top) top = max_top; dirty = 1; }
    if (nav[2] && top > 0) { top -= ROWS - 1; if (top < first() + 1) top = 0; dirty = 1; }
    if (nav[4]) open = 0;
}
int zn_changed(void) { int d = dirty; dirty = 0; return open && d; }
int zn_row(int r, char *buf) {
    int row = 0, i = 0;
    if (top == 0 && r >= first()) return 0;
    while (i < len && row < top + r) { while (i < len && text[i] != '\n') i++; i++; row++; }
    if (i >= len) return 0;
    int n = 0;
    while (i < len && text[i] != '\n') { if (n < ZN_LINE_MAX) buf[n++] = text[i]; i++; }
    buf[n] = 0;
    return 1;
}
