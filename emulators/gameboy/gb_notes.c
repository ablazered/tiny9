#include "gb_notes.h"

static const char *txt;
static int len, page, open, dirty;
void gn_set(const char *text, int n) { txt = text; len = n; page = 0; open = n > 0; dirty = 1; }
int gn_open(void) { return open; }
int gn_changed(void) { int d = dirty; dirty = 0; return d; }
static int lines(void) { int n = 0; for (int i = 0; i < len; i++) n += txt[i] == '\n'; return n; }
/* Page 0 holds the lines up to the first blank line (machine, license, origin). The license text starts on page 1 with GN_ROWS lines per page. */
static int first(void) { int n = 0, i = 0; while (i < len && n < GN_ROWS - 2) { int e = i; while (e < len && txt[e] != '\n') e++; if (e == i) break; n++; i = e + 1; } return n; }
int gn_first_page(void) { return page == 0 && lines() > first(); }
void gn_update(const uint8_t *nav) {
    if (nav[4]) { open = 0; return; }
    int rest = lines() - first() - 1, pages = 1 + (rest > 0 ? (rest + GN_ROWS - 1) / GN_ROWS : 0);
    if (nav[3] && page + 1 < pages) { page++; dirty = 1; }
    if (nav[2] && page > 0) { page--; dirty = 1; }
}
int gn_row(int r, char *buf) {
    int want = page ? first() + 1 + (page - 1) * GN_ROWS + r : r, at = 0, i = 0;
    if (page == 0 && r >= first()) return 0;
    while (i < len && at < want) { if (txt[i] == '\n') at++; i++; }
    if (i >= len) return 0;
    int n = 0;
    while (i < len && txt[i] != '\n' && n < GN_LINE_MAX) buf[n++] = txt[i++];
    buf[n] = 0;
    return 1;
}
