#include "../../engine/include/tc_api.h"
#include "mus.h"

enum { CW = 6, CH = 10, COL = 14, ROWNO = 3, STARS = 48 };    /* CW x CH is the font 0 cell. COL (one channel, "C-4 01 40 A0F ") and ROWNO (the row number) are widths in cells. */

static int W, H;
static int8_t sine[256];
static struct { int16_t x, y; uint8_t speed; } star[STARS];
static int ready, scroll_x;

static void setup(void) {
    double s = 0, c = 1, k = 0.024541228522912288;            /* rotation by 2 pi / 256 */
    for (int i = 0; i < 256; i++) { sine[i] = (int8_t)(s * 127); double ns = s + k * c, nc = c - k * ns; s = ns; c = nc; }
    for (int i = 0; i < STARS; i++) { star[i].x = (int16_t)rndi(640); star[i].y = (int16_t)rndi(32); star[i].speed = (uint8_t)(1 + rndi(3)); }
    ready = 1;
}

static char *put(char *p, const char *s) { while (*s) *p++ = *s++; return p; }
static char *put_dec(char *p, int v, int digits) { char t[12]; int n = 0; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v || n < digits); while (n) *p++ = t[--n]; return p; }
static char *put_hex2(char *p, int v) { *p++ = "0123456789ABCDEF"[(v >> 4) & 15]; *p++ = "0123456789ABCDEF"[v & 15]; return p; }
static char *put_time(char *p, uint32_t samples) { uint32_t s = samples / 22050; p = put_dec(p, (int)(s / 60), 1); *p++ = ':'; return put_dec(p, (int)(s % 60), 2); }
static const char *title(void) {
    static char t[MU_NAME_MAX + 1];
    if (mu.mod.title[0]) return mu.mod.title;
    int i = 0;
    while (mu.notes[i] && mu.notes[i] != '\n' && i < MU_NAME_MAX) { t[i] = mu.notes[i]; i++; }
    t[i] = 0;
    return i ? t : "untitled";
}
static void right(const char *s, int y) { print(s, W - 2 - text_width(s), y); }

static void print_n(const char *s, int n, int x, int y) {
    char b[96]; int i = 0;
    while (s[i] && i < n && i < 95) { b[i] = s[i]; i++; }
    if (s[i] && i > 1) { b[i - 1] = '.'; }
    b[i] = 0;
    print(b, x, y);
}

static void author(char *out, int cap) {
    const char *s = mu.notes;
    int i = 0;
    while (*s && *s != '\n') s++;
    if (*s == '\n') s++;
    while (s[i] && s[i] != '\n' && i < cap - 1) { out[i] = s[i]; i++; }
    if (!i) { const char *t = mu.mod.tracker; while (t[i] && i < cap - 1) { out[i] = t[i]; i++; } }
    out[i] = 0;
}

int mu_visible_channels(void) {
    int w = width(), n = (w - 4 - ROWNO * CW) / (COL * CW);
    if (n < 1) n = 1;
    return n > mu.mod.channels ? mu.mod.channels : n;
}

/* Elapsed part of the audible row, 0..255. */
static int row_frac(void) {
    const mt_row *e = &mu.tl.rows[mu.cur];
    uint32_t len = (uint32_t)e->ticks * (uint32_t)mt_tick_len(22050, e->tempo);
    uint32_t in = mu.pos > e->at ? mu.pos - e->at : 0;
    return len ? (int)(in >= len ? 255 : in * 256 / len) : 0;
}

static void header(int y) {
    char b[96], *p;
    const mt_row *e = &mu.tl.rows[mu.cur];
    p = put_time(b, mu.pos); *p++ = '/'; p = put_time(p, mu.tl.end); *p = 0;
    int tw = text_width(b);
    right(b, y + 3);
    font(2);
    print_n(title(), (W - tw - 12) / 8, 2, y);
    font(0);
    author(b, 60);
    p = put(b + 64, "ORD "); p = put_dec(p, e->seq, 2); *p++ = '/'; p = put_dec(p, mu.mod.seq_len - 1, 2);
    p = put(p, "  PAT "); p = put_dec(p, mu.mod.seq[e->seq], 2); p = put(p, "  ROW "); p = put_hex2(p, e->row);
    p = put(p, "  SPD "); p = put_dec(p, e->ticks, 1); p = put(p, "  BPM "); p = put_dec(p, e->tempo, 1); *p = 0;
    int pw = text_width(b + 64);
    right(b + 64, y + 18);
    print_n(b, (W - pw - 12) / CW, 2, y + 18);
    hline(0, W - 1, y + 29);
}

static void bars(int x0, int y, int vis) {
    char b[8];
    for (int i = 0; i < vis; i++) {
        int c = mu.ch0 + i, x = x0 + i * COL * CW, w = (COL - 1) * CW - 18;
        char *p = b; *p++ = 'C'; p = put_dec(p, c + 1, 2); *p = 0;
        print(b, x, y);
        rect_wh(x + 18, y + 1, w, 7);
        int lv = mu.lev[c] * (w - 2) / (64 * 256), pk = mu.peak[c] * (w - 2) / (64 * 256);
        if (lv > 0) rectfill_wh(x + 19, y + 2, lv, 5);
        if (pk > 0) line(x + 19 + pk, y, x + 19 + pk, y + 8);
    }
    if (mu.ch0 > 0) print("<", 0, y);
    if (mu.ch0 + vis < mu.mod.channels) print(">", W - CW, y);
}

static void pattern_view(int top, int bottom, int vis) {
    const mm_module *m = &mu.mod;
    const mt_row *e = &mu.tl.rows[mu.cur];
    int mid = (top + bottom) / 2 - CH / 2, off = row_frac() * CH / 256;
    int above = (mid - top) / CH + 2, below = (bottom - mid) / CH + 2;
    int x0 = 2 + ROWNO * CW;
    clip(0, top, W, bottom - top);
    for (int r = e->row - above; r <= e->row + below; r++) {
        if (r < 0 || r >= mu.cells_rows) continue;
        int y = mid + (r - e->row) * CH - off;
        char b[8 + COL * MM_CH_MAX], *p = put_hex2(b, r);
        *p++ = ' ';
        for (int i = 0; i < vis; i++) {
            const mm_cell *n = &mu.cells[r * m->channels + mu.ch0 + i];
            mm_text_key(n->key, p); p += 3; *p++ = ' ';
            mm_text_ins(n->ins, p); p += 2; *p++ = ' ';
            mm_text_vol(n->vol, p); p += 2; *p++ = ' ';
            mm_text_fx(m, n->fx, n->param, p); p += 3; *p++ = ' ';
        }
        *p = 0;
        print(b, 2, y + 1);
    }
    for (int i = 1; i <= vis; i++) line(x0 + i * COL * CW - 4, top, x0 + i * COL * CW - 4, bottom - 1);
    line(x0 - 4, top, x0 - 4, bottom - 1);
    drawmode(DRAW_XOR);
    rectfill_wh(0, mid, W, CH);
    drawmode(DRAW_INK);
    clip_reset();
}

static void foot(int top, int h) {
    for (int i = 0; i < STARS; i++) {
        star[i].x = (int16_t)(star[i].x - star[i].speed);
        if (star[i].x < 0) { star[i].x = (int16_t)(W + rndi(40)); star[i].y = (int16_t)rndi(h > 2 ? h - 2 : 1); }
        if (star[i].x < W) pset(star[i].x, top + 1 + star[i].y % (h - 2), 7);
    }
    if (mu.scroll_len < 1) return;
    font(2);
    int span = mu.scroll_len * 8, amp = h > 22 ? (h - 17) / 2 : 1, base = top + (h - 16) / 2;
    scroll_x = (scroll_x + 2) % span;
    char ch[2] = {0, 0};
    for (int x = -(scroll_x % 8), i = scroll_x / 8; x < W; x += 8, i++) {
        ch[0] = mu.scroll[i % mu.scroll_len];
        if (ch[0] == ' ') continue;
        int y = base + sine[(uint8_t)((x + frame() * 3) / 2)] * amp / 127;
        print(ch, x, y);
    }
    font(0);
}

static void small(void) {
    char b[48], *p;
    const mt_row *e = &mu.tl.rows[mu.cur];
    print_n(title(), W / CW, 0, 0);
    p = put(b, "O"); p = put_dec(p, e->seq, 2); p = put(p, " R"); p = put_hex2(p, e->row); *p++ = ' '; p = put_time(p, mu.pos); *p = 0;
    print(b, 0, CH);
    int n = mu.mod.channels, top = 2 * CH + 2, bw = W / n;
    for (int c = 0; c < n; c++) {
        int h = mu.lev[c] * (H - top) / (64 * 256);
        if (h > 0) rectfill_wh(c * bw, H - h, bw > 2 ? bw - 1 : 1, h);
    }
}

void mu_draw(void) {
    W = width(); H = height();
    if (!ready) setup();
    cls(0); color(7); font(0);
    if (!mu.loaded) { print_n(mu.msg[0] ? mu.msg : "...", W / CW - 1, 2, H / 2 - CH / 2); return; }
    if (W < 200 || H < 120) { small(); return; }
    int vis = mu_visible_channels(), foot_h = H >= 200 ? 32 : 22;
    header(1);
    bars(2 + ROWNO * CW, 33, vis);
    hline(0, W - 1, 44);
    pattern_view(45, H - foot_h, vis);
    hline(0, W - 1, H - foot_h);
    foot(H - foot_h, foot_h);
    if (!mu.playing || mu.paused) { color(0); rectfill_wh(W / 2 - 30, 60, 60, 14); color(7); rect_wh(W / 2 - 30, 60, 60, 14); print(mu.paused ? "PAUSED" : "STOPPED", W / 2 - (mu.paused ? 18 : 21), 62); }
}
