/* On-screen keyboard (API in tc.h), drawn over the frozen last frame. Engine statics and fb_saved hold its state, so hibernation keeps it open. */
#include "kbd_layout.inc"

enum { KBD_IDLE, KBD_PENDING, KBD_OPEN, KBD_DONE, KBD_CANCELED };    /* KBD_PENDING: requested, opens after the frame. KBD_DONE and KBD_CANCELED: the result waits for kbd(). */
enum { KBD_PROMPT_BYTES = 96, KBD_QUEUE = 16 };
enum { KBD_CHANGED = 1, KBD_FINISH = 2, KBD_ABORT = 4 };

static int kbd_state, kbd_flags, kbd_max, kbd_chars, kbd_len;
static int kbd_upper, kbd_set_i, kbd_chunk, kbd_cur;
static char kbd_text[TC_KBD_BYTES], kbd_prompt[KBD_PROMPT_BYTES];
static uint32_t kbd_q[KBD_QUEUE];
static int kbd_qn;
static int kbd_pick, kbd_pick_for;                                  /* kbd_pick: the layout language that the player chose, plus 1 (0: none). kbd_pick_for: the console language at the time of that choice. */

static void kbd_run_start(void) { kbd_state = KBD_IDLE; kbd_qn = 0; kbd_pick = 0; }

static int kbd_encode(uint32_t cp, char *o) {
    if (cp < 0x80) { o[0] = (char)cp; return 1; }
    if (cp < 0x800) { o[0] = (char)(0xC0 | cp >> 6); o[1] = (char)(0x80 | (cp & 63)); return 2; }
    if (cp < 0x10000) { o[0] = (char)(0xE0 | cp >> 12); o[1] = (char)(0x80 | (cp >> 6 & 63)); o[2] = (char)(0x80 | (cp & 63)); return 3; }
    o[0] = (char)(0xF0 | cp >> 18); o[1] = (char)(0x80 | (cp >> 12 & 63)); o[2] = (char)(0x80 | (cp >> 6 & 63)); o[3] = (char)(0x80 | (cp & 63));
    return 4;
}

static int kbd_push(uint32_t cp) {
    if (kbd_chars >= kbd_max || cp < 32 || cp == 127 || !tc_font_has(cp)) return 0;
    if ((kbd_flags & TC_KBD_DIGITS) && (cp < '0' || cp > '9')) return 0;
    kbd_len += kbd_encode(cp, kbd_text + kbd_len);
    kbd_text[kbd_len] = 0;
    kbd_chars++;
    return 1;
}

static int kbd_pop(void) {
    if (!kbd_len) return 0;
    kbd_len = tc_utf8_cut(kbd_text, kbd_len - 1);
    kbd_text[kbd_len] = 0;
    kbd_chars--;
    return 1;
}

int tc_kbd_open(const char *prompt, const char *def, int maxlen, int flags) {
    tc_chip_acc.pixels += TC_COST_KBD_CALL;
    if (kbd_state == KBD_PENDING || kbd_state == KBD_OPEN) return -1;
    kbd_max = maxlen < 1 ? 1 : maxlen > TC_KBD_CHARS ? TC_KBD_CHARS : maxlen;
    kbd_flags = flags & (TC_KBD_DIGITS | TC_KBD_UPPER);
    kbd_len = kbd_chars = 0;
    kbd_text[0] = 0;
    for (const char *p = def ? def : ""; ; ) {
        const uint32_t cp = tc_utf8_next(&p);
        if (!cp) break;
        kbd_push(cp);
    }
    int n = 0;
    while (prompt && prompt[n]) n++;
    n = tc_utf8_cut(prompt ? prompt : "", n < KBD_PROMPT_BYTES - 1 ? n : KBD_PROMPT_BYTES - 1);
    memcpy(kbd_prompt, prompt, (size_t)n);
    kbd_prompt[n] = 0;
    kbd_upper = (flags & TC_KBD_UPPER) != 0;
    kbd_set_i = kbd_chunk = kbd_cur = 0;
    kbd_qn = 0;
    kbd_state = KBD_PENDING;
    return 0;
}

int tc_kbd(void *dst, int cap) {
    tc_chip_acc.pixels += TC_COST_KBD_CALL;
    if (kbd_state == KBD_CANCELED) { kbd_state = KBD_IDLE; return -2; }
    if (kbd_state != KBD_DONE) return -1;
    kbd_state = KBD_IDLE;
    const int n = cap < 1 ? 0 : tc_utf8_cut(kbd_text, kbd_len < cap - 1 ? kbd_len : cap - 1);
    if (cap > 0) { memcpy(dst, kbd_text, (size_t)n); ((char *)dst)[n] = 0; }
    return n;
}

int tc_kbd_active(void) { return kbd_state == KBD_OPEN; }
void tc_kbd_key(uint32_t key) { if (kbd_state == KBD_OPEN && kbd_qn < KBD_QUEUE) kbd_q[kbd_qn++] = key; }

typedef struct { int big, tall, s, kfont, kw, kh, ko, px, py, pw, ph, pad, prompt_y, in_y, in_h, gx, gy, cell_w, cell_h, cols, rows, hint_y, hint_lines; } kbd_geo;

static int kbd_lang_now(void) { return kbd_pick && kbd_pick_for == lang ? kbd_pick - 1 : lang; }
static const kbd_layout *kbd_layout_now(void) { return kbd_flags & TC_KBD_DIGITS ? &KBD_DIGITS_ONLY : &KBD_LAYOUTS[kbd_lang_now()]; }

static int kbd_set_len(const kbd_set *st) {
    int n = 0;
    for (const char *p = st->keys; tc_utf8_next(&p); ) n++;
    return n;
}

static int kbd_set_keys(const kbd_set *st) { return kbd_set_len(st) + (st == &SET_SIGNS); }

static int kbd_set_cells(const kbd_set *st) {
    int w = 1;
    for (const char *p = st->keys; ; ) {
        const uint32_t cp = tc_utf8_next(&p);
        if (!cp) return w;
        if (tc_cells(cp) > w) w = tc_cells(cp);
    }
}

static uint32_t kbd_cp_at(const kbd_set *st, int i) {
    if (st == &SET_SIGNS && i == kbd_set_len(st)) return KBD_LANG_KEY;
    const char *p = st->keys;
    uint32_t cp = 0;
    for (int k = 0; k <= i && (cp = tc_utf8_next(&p)) != 0; k++) {}
    return cp;
}

static void kbd_shape(const kbd_set *st, const kbd_geo *g, int rows_cap, int *cols, int *rows, int *cell_w) {
    *cell_w = kbd_set_cells(st) * g->kw + (g->big ? 10 : kbd_set_cells(st) > 1 ? 4 : 6);
    int c = (g->pw - 2 * g->pad) / *cell_w;
    if (c > (g->big ? 13 : 16)) c = g->big ? 13 : 16;
    if (st->cols_cap && c > st->cols_cap) c = st->cols_cap;
    *cols = c < 1 ? 1 : c;
    const int need = (kbd_set_keys(st) + *cols - 1) / *cols;
    *rows = need < rows_cap ? need : rows_cap;
}

static kbd_geo kbd_geometry(int set_i) {
    const kbd_layout *lay = kbd_layout_now();
    const int w = tc_width(), h = tc_height();
    kbd_geo g;
    memset(&g, 0, sizeof g);
    g.big = w >= 224 && h >= 150;
    g.tall = h >= 200;
    g.s = g.big ? 2 : 1;
    const int m = g.big ? 8 : 0, top = g.big ? (g.tall ? 8 : 2) : 0, bottom = g.big ? (g.tall ? 8 : 2) : 0;
    g.pw = w - 2 * m;
    g.pad = g.big ? 12 : 1;
    const int wide = !g.big && kbd_set_cells(lay->sets[set_i]) > 1;   /* Kana glyphs are 12x12 and need a 16 px cell, so a small display shows them in two rows. */
    g.kfont = g.big ? 0 : wide ? 2 : 1;
    g.kw = g.big ? 12 : wide ? 8 : 6;
    g.kh = g.big ? 20 : wide ? 16 : 12;
    g.cell_h = g.big ? (g.tall ? 22 : 20) : wide ? 16 : 11;
    g.ko = g.big || wide ? 0 : -1;                                 /* A 12-row glyph is shown in an 11-row cell, so a glyph with ink in its top row is drawn 1 row higher. */
    const int prompt_h = 10 * g.s + (g.big ? 4 : 0), gap = g.big ? (g.tall ? 6 : 2) : 0;
    g.in_h = 10 * g.s + (g.big ? (g.tall ? 8 : 4) : 1);
    g.hint_lines = g.big && g.tall ? 2 : 1;
    int hint_h = 10 * g.hint_lines + (g.big ? 4 : 0);
    const int fixed = top + prompt_h + g.in_h + gap + bottom;
    int cap = (h - 2 * m - fixed - gap - hint_h) / g.cell_h;
    if (cap < (g.big ? 2 : 1)) { g.hint_lines = 0; hint_h = 0; cap = (h - 2 * m - fixed) / g.cell_h; }
    cap = cap < 1 ? 1 : cap > (g.big ? 5 : 4) ? (g.big ? 5 : 4) : cap;
    int most = 1;
    for (int k = 0; k < lay->n; k++) {
        int c, r, cw;
        kbd_shape(lay->sets[k], &g, cap, &c, &r, &cw);
        if (r > most) most = r;
    }
    kbd_shape(lay->sets[set_i], &g, cap, &g.cols, &g.rows, &g.cell_w);
    g.ph = g.big ? fixed + most * g.cell_h + (hint_h ? gap + hint_h : 0) : h;
    g.py = g.big ? (h - g.ph) / 2 : 0;
    g.px = m;
    g.prompt_y = g.py + top;
    g.in_y = g.prompt_y + prompt_h;
    g.gy = g.in_y + g.in_h + gap;
    g.hint_y = g.py + g.ph - bottom - hint_h + (g.big ? 4 : 0);
    g.gx = g.px + (g.pw - g.cols * g.cell_w) / 2;
    return g;
}

static int kbd_chunks(int set_i) {
    const kbd_geo g = kbd_geometry(set_i);
    const int per = g.cols * g.rows, n = kbd_set_keys(kbd_layout_now()->sets[set_i]);
    return (n + per - 1) / per;
}

static int kbd_page_of(int *total) {
    int before = 0, all = 0;
    for (int i = 0; i < kbd_layout_now()->n; i++) {
        if (i == kbd_set_i) before = all;
        all += kbd_chunks(i);
    }
    *total = all;
    return before + kbd_chunk + 1;
}

static uint32_t kbd_key_under_cursor(void);

/* Test probe: 0 cols, 1 rows, 2 right, 3 bottom, 4 hint y, 5 pages, 6 kw, 7 kh, 8 panel bottom, 9 chars, 10 hint lines, 11 lang, 12 on lang key, 13 font h */
int tc_kbd_probe(int what) {
    const kbd_geo g = kbd_geometry(kbd_set_i);
    int total;
    switch (what) {
    case 0: return g.cols;
    case 1: return g.rows;
    case 2: return g.gx + g.cols * g.cell_w;
    case 3: return g.gy + g.rows * g.cell_h;
    case 4: return g.hint_lines ? g.hint_y : 0;
    case 5: kbd_page_of(&total); return total;
    case 6: return g.cell_w;
    case 7: return g.cell_h;
    case 8: return g.py + g.ph;
    case 9: return kbd_chars;
    case 10: return g.hint_lines;
    case 11: return kbd_lang_now();
    case 12: return kbd_key_under_cursor() == KBD_LANG_KEY;
    default: return g.kh;
    }
}

static void kbd_move(int dx, int dy) {
    const kbd_geo g = kbd_geometry(kbd_set_i);
    const int per = g.cols * g.rows, left = kbd_set_keys(kbd_layout_now()->sets[kbd_set_i]) - kbd_chunk * per, cnt = left < per ? left : per;
    const int rows = (cnt + g.cols - 1) / g.cols;
    int row = kbd_cur / g.cols, col = kbd_cur % g.cols;
    int rl = cnt - row * g.cols < g.cols ? cnt - row * g.cols : g.cols;
    if (dx) col = (col + dx + rl) % rl;
    if (dy) {
        row = (row + dy + rows) % rows;
        rl = cnt - row * g.cols < g.cols ? cnt - row * g.cols : g.cols;
        if (col >= rl) col = rl - 1;
    }
    kbd_cur = row * g.cols + col;
}

static void kbd_next_page(void) {
    if (kbd_chunk + 1 < kbd_chunks(kbd_set_i)) kbd_chunk++;
    else { kbd_set_i = (kbd_set_i + 1) % kbd_layout_now()->n; kbd_chunk = 0; }
    kbd_cur = 0;
}

static uint32_t kbd_key_under_cursor(void) {
    const kbd_geo g = kbd_geometry(kbd_set_i);
    const uint32_t cp = kbd_cp_at(kbd_layout_now()->sets[kbd_set_i], kbd_chunk * g.cols * g.rows + kbd_cur);
    return kbd_upper ? kbd_upper_of(cp) : cp;
}

static void kbd_switch_lang(void) {                       /* The signs page is the last set of every layout, so the cursor stays on the language key. */
    kbd_pick = (kbd_lang_now() + 1) % TC_LANGS + 1;
    kbd_pick_for = lang;
    kbd_set_i = kbd_layout_now()->n - 1;
}

static int kbd_buttons(uint32_t b) {
    int r = 0;
    if (b & TC_BTN_LEFT) { kbd_move(-1, 0); r |= KBD_CHANGED; }
    if (b & TC_BTN_RIGHT) { kbd_move(1, 0); r |= KBD_CHANGED; }
    if (b & TC_BTN_UP) { kbd_move(0, -1); r |= KBD_CHANGED; }
    if (b & TC_BTN_DOWN) { kbd_move(0, 1); r |= KBD_CHANGED; }
    if (b & TC_BTN_A) {
        const uint32_t cp = kbd_key_under_cursor();
        if (cp == KBD_LANG_KEY) kbd_switch_lang(); else kbd_push(cp);
        r |= KBD_CHANGED;
    }
    if (b & TC_BTN_B) { kbd_pop(); r |= KBD_CHANGED; }
    if (b & TC_BTN_X) { kbd_push(' '); r |= KBD_CHANGED; }
    if ((b & TC_BTN_Y) && !(kbd_flags & TC_KBD_DIGITS)) { kbd_upper = !kbd_upper; r |= KBD_CHANGED; }
    if (b & TC_BTN_SELECT) { kbd_next_page(); r |= KBD_CHANGED; }
    if (b & TC_BTN_START) r |= KBD_FINISH;
    return r;
}

static int kbd_event(uint32_t key) {
    switch (key) {
    case TC_KEY_BACKSPACE: kbd_pop(); break;
    case TC_KEY_ENTER: return KBD_FINISH;
    case TC_KEY_ESCAPE: return KBD_ABORT;
    case TC_KEY_TAB: kbd_next_page(); break;
    case TC_KEY_LEFT: kbd_move(-1, 0); break;
    case TC_KEY_RIGHT: kbd_move(1, 0); break;
    case TC_KEY_UP: kbd_move(0, -1); break;
    case TC_KEY_DOWN: kbd_move(0, 1); break;
    default: kbd_push(key);
    }
    return KBD_CHANGED;
}

static void kbd_pair(char *o, int a, int b) {
    char t[8];
    int n = 0;
    do t[n++] = (char)('0' + a % 10); while ((a /= 10) > 0);
    while (n) *o++ = t[--n];
    *o++ = '/';
    n = 0;
    do t[n++] = (char)('0' + b % 10); while ((b /= 10) > 0);
    while (n) *o++ = t[--n];
    *o = 0;
}

static void kbd_paint_prompt(const kbd_geo *g) {
    const int bx = g->px + g->pad, bw = g->pw - 2 * g->pad;
    char mark[12] = "", fit[KBD_PROMPT_BYTES];
    int total;
    kbd_pair(mark, kbd_page_of(&total), total);
    const int mw = total > 1 ? tc_text_width(mark) + 6 : 0;
    tc_text_fit(kbd_prompt, bw / g->s - mw, fit, sizeof fit);
    tc_text_scaled(fit, bx, g->prompt_y, g->s, g->s);
    if (total > 1) tc_text_scaled(mark, bx + bw - tc_text_width(mark), g->prompt_y + (10 * g->s - 10) / 2, 1, 1);
}

static void kbd_paint_text(const kbd_geo *g) {
    const int s = g->s, bx = g->px + g->pad, bw = g->pw - 2 * g->pad, inset = g->big ? 6 : 0;
    char count[12] = "";
    kbd_pair(count, kbd_chars, kbd_max);
    const int cw = tc_text_width(count) + 6;
    const int room = (bw - 2 * inset) / s - cw - 6;
    const char *t = kbd_text;
    const int cut = tc_text_width(t) > room;
    while (cut && *t && tc_text_width(t) > room - 6) tc_utf8_next(&t);
    const int y = g->in_y + (g->in_h - 10 * s) / 2 - (g->big ? 1 : 0);
    int x = bx + inset;
    if (cut) x += tc_text_scaled("\xE2\x80\xA6", x, y, s, s);
    x += tc_text_scaled(t, x, y, s, s);
    if (kbd_chars < kbd_max) tc_rectfill(x, y + 10 * s - s, 5 * s, s);
    if (g->big) tc_rect(bx, g->in_y, bw, g->in_h - 2);
    else tc_rectfill(bx, g->in_y + g->in_h - 1, bw, 1);
    tc_text_scaled(count, bx + bw - inset - tc_text_width(count), g->big ? g->in_y + (g->in_h - 2 - 10) / 2 : g->in_y, 1, 1);
}

static int kbd_ink_in_top_row(uint32_t cp) {
    return (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) || cp == 0x178 || cp == 0x401 || cp == 0x407 || cp == 0x419 || cp == 0x490;
}

static void kbd_paint_keys(const kbd_geo *g) {
    const kbd_set *st = kbd_layout_now()->sets[kbd_set_i];
    const int per = g->cols * g->rows, first = kbd_chunk * per;
    for (int i = 0; i < per; i++) {
        uint32_t cp = kbd_cp_at(st, first + i);
        if (!cp) break;
        if (kbd_upper) cp = kbd_upper_of(cp);
        char key[5];
        key[kbd_encode(cp, key)] = 0;
        const int face = cp == KBD_LANG_KEY;
        const char *label = face ? KBD_LANG_LABEL[kbd_lang_now()] : key;
        const int x = g->gx + (i % g->cols) * g->cell_w, y = g->gy + (i / g->cols) * g->cell_h, sel = i == kbd_cur;
        tc_font(face ? 0 : g->kfont);
        const int up = g->big || face || !kbd_ink_in_top_row(cp) ? 0 : -g->ko;
        const int lw = tc_text_width(label) + 4, bw = face && lw > g->cell_w ? lw : g->cell_w;
        if (sel) { tc_color(1); tc_rectfill(x + (g->cell_w - bw) / 2 + (g->big ? 1 : 0), y - (face && g->kfont == 1 ? 1 : up), bw - (g->big ? 2 : 0), g->big ? g->cell_h - 1 : g->kfont == 1 ? 12 : g->cell_h); }
        tc_color(!sel);
        const int ks = face ? 1 : g->s, ky = face ? (g->cell_h - 10) / 2 : -up + (cp == '\'' && g->kfont == 1 ? 2 : 0);   /* The apostrophe is drawn 2 rows lower, or it reads as a cedilla of the letter above. */
        tc_text_scaled(label, x + (g->cell_w - tc_text_width(label) * ks) / 2, y + ky, ks, ks);
    }
    tc_font(0);
    tc_color(1);
}

static void kbd_paint_hint(const kbd_geo *g) {
    const char *h = tr(S_KBD_HINT, g->big);
    for (int k = 0; k < g->hint_lines && *h; k++) {
        char line[64];
        int n = 0;
        while (h[n] && h[n] != '\n' && n < (int)sizeof line - 1) { line[n] = h[n]; n++; }
        line[n] = 0;
        tc_text_scaled(line, g->px + (g->pw - tc_text_width(line)) / 2, g->hint_y + 10 * k, 1, 1);
        h += n + (h[n] == '\n');
    }
}

static void kbd_paint(void) {
    const kbd_geo g = kbd_geometry(kbd_set_i);
    tc_color(0);
    tc_rectfill(g.px, g.py, g.pw, g.ph);
    tc_color(1);
    if (g.big) { tc_rect(g.px, g.py, g.pw, g.ph); tc_rect(g.px + 2, g.py + 2, g.pw - 4, g.ph - 4); }
    kbd_paint_prompt(&g);
    kbd_paint_text(&g);
    kbd_paint_keys(&g);
    kbd_paint_hint(&g);
    tc_present(screen);
}

static void kbd_draw(void) {
    int dither = tc.dither, mode = tc.drawmode, step = tc.text_step, icons = tc.icons, font = tc.font;
    tc_surface_end();
    tc_modes(16, TC_DRAW_INK);
    tc.text_step = tc.icons = 0;
    tc.font = 0;
    kbd_paint();
    tc_modes(dither, mode);
    tc.text_step = step;
    tc.icons = icons;
    tc.font = font;
}

static void kbd_enter(void) {
    kbd_state = KBD_OPEN;
    tc_save_flush();
    saved = tc;
    memcpy(tc_arena_blocks()->fb_saved, tc.fb, (size_t)tc_phys_bytes());
    menu_frame();
    tc_audio_pause(1);
    tc_input_menu_begin();
    kbd_draw();
}

static void kbd_close(uint32_t now_ms, int done) {
    kbd_state = done ? KBD_DONE : KBD_CANCELED;
    game_restore();
    tc_present(screen);
    chrome_paint(screen, tc_output_inverted() ? 0xFF : 0x00);
    tc_audio_pause(0);
    tc_input_swallow();
    acc = 0;
    chip_resync();
    last_ms = now_ms;
}

static int kbd_step(uint32_t now_ms, int cancel) {
    int r = cancel ? KBD_ABORT : 0;
    r |= kbd_buttons(tc_input_menu_pressed());
    for (int i = 0; i < kbd_qn; i++) r |= kbd_event(kbd_q[i]);
    kbd_qn = 0;
    if (r & (KBD_ABORT | KBD_FINISH)) { kbd_close(now_ms, !(r & KBD_ABORT)); return 1; }
    if (!(r & KBD_CHANGED)) return 0;
    kbd_draw();
    return 1;
}
