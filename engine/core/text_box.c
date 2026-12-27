/* Text box. Lines break at spaces and \n, and a word wider than the box is cut. A Chinese or Japanese character takes two cells (see tc_break_ok). */
#include "tc.h"
#include "tc_state.h"
#include "gfx_cost.h"

enum { LINE_BYTES = 512 };

typedef struct { const char *p, *end; } cursor;

static uint32_t next(cursor *c) {
    if (c->p >= c->end || !*c->p) return 0;
    const char *q = c->p;
    uint32_t cp = tc_utf8_next(&q);
    if (q > c->end) q = c->end;
    c->p = q;
    return cp;
}

static const char *take_line(const char *at, const char *end, int maxc, const char **from, const char **to, int *n, int *more) {
    cursor c = {at, end};
    const char *brk = NULL, *brk_after = NULL;
    int brk_n = 0, cnt = 0;
    uint32_t prev = 0;
    *from = at;
    for (;;) {
        const char *before = c.p;
        uint32_t cp = next(&c);
        if (!cp) { *to = before; *n = cnt; *more = 0; return before; }
        if (cp == '\n') { *to = before; *n = cnt; *more = c.p < end && *c.p; return c.p; }
        const int cw = tc_cells(cp);
        if (cp != ' ' && prev && tc_break_ok(prev, cp)) { brk = before; brk_n = cnt; brk_after = before; }
        if (cnt > 0 && cnt + cw > maxc) {
            if (cp == ' ') { *to = before; *n = cnt; while (c.p < end && *c.p == ' ') c.p++; *more = c.p < end && *c.p; return c.p; }
            if (brk) { *to = brk; *n = brk_n; *more = 1; return brk_after; }
            *to = before; *n = cnt; *more = 1;
            return before;
        }
        if (cp == ' ') {
            brk = before; brk_n = cnt;
            const char *q = c.p;
            while (q < end && *q == ' ') q++;
            brk_after = q;
        }
        prev = cp;
        cnt += cw;
    }
}

/* align: 0 left, 1 center, 2 right. Returns the number of lines. The text height is that number times tc_font_h(). */
int tc_textbox(const char *s, int len, int x, int y, int w, int align, int draw) {
    int adv = tc_font_w(), maxc = w / adv < 1 ? 1 : w / adv, lines = 0;
    const char *at = s, *end = s + len;
    tc_scale();
    tc_chip_acc.pixels += TC_COST_TEXTBOX_CALL + (uint32_t)len / TC_COST_TEXTBOX_CHARS;
    for (int more = len > 0; more;) {
        const char *from, *to;
        int n;
        at = take_line(at, end, maxc, &from, &to, &n, &more);
        if (draw) {
            char line[LINE_BYTES];
            int bytes = (int)(to - from) < LINE_BYTES - 1 ? (int)(to - from) : tc_utf8_cut(from, LINE_BYTES - 1);
            for (int i = 0; i < bytes; i++) line[i] = from[i];
            line[bytes] = 0;
            int room = w - n * adv;
            tc_text(line, x + (align == 1 ? room / 2 : align == 2 ? room : 0), y + lines * tc_font_h());
        }
        lines++;
    }
    return lines;
}
