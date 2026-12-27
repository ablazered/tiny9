/* C Example for the Tiny9 console: a C program built to WebAssembly. Copy it when you write a game in C, or an emulator or a
 * layer for another system: it has every part such a program has, in one file.
 *   1. the exports init, update, draw: the whole shape of a program
 *   2. drawing, text, input (buttons are indices, BTN_* in tc_api.h), sound (a 12-byte block), a save (bytes at an offset)
 *   3. a DATA CART: the program declares the extension "memo" (pack.sh: --opens memo). A file the user opens becomes a cart of its
 *      own: the console calls cart_file, cart_buffer and cart_start, and the program shows the file. Every such file has its own
 *      save (here: the viewer mode and the scroll), apart from the program's save.
 *   4. pcm_push: raw samples into the mixer, used once, for the click of the mode switch (an emulator calls it every frame).
 * No libc: numbers are written by hand (tc_api.h has print, not printf). The header texts of a Lua game are flags of pack.py here.
 * Build: sh examples/c-example/build.sh   Pack with a sample file: sh examples/c-example/pack.sh */
#include "../../engine/include/tc_api.h"

enum { BUF_MAX = 4096, CH = 10, CW = 6, COLS_MAX = 78 };   /* font 0: a cell of 6 x 10 pixels */

static int W, H, S, cols;                         /* usable screen (height() is 12 rows shorter with --hints), square size, text columns */

static void layout(void) {                        /* sizes come from the display, never from constants */
    W = width(); H = height();
    S = W / 20 > 4 ? W / 20 : 4;
    cols = W / CW < COLS_MAX ? W / CW : COLS_MAX;
}

/* ---- text helpers: a line is built in a char buffer, then printed ---------------------------------------------------- */
static char *put_int(char *p, int v) {
    char t[12]; int n = 0; unsigned u = v < 0 ? 0u - (unsigned)v : (unsigned)v;
    if (v < 0) *p++ = '-';
    do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    while (n) *p++ = t[--n];
    return p;
}
static char *put_str(char *p, const char *s) { while (*s) *p++ = *s++; return p; }
static char *put_hex(char *p, int v, int digits) {
    for (int i = digits - 1; i >= 0; i--) *p++ = "0123456789abcdef"[(v >> (4 * i)) & 15];
    return p;
}
static void center(const char *s, int y) { print(s, (W - text_width(s)) / 2, y); }

/* ---- sound: an sfx block is 12 bytes (core/tc.h): wave, volume, freq (2), slide (2), attack, decay, sustain, hold, release, vibrato */
static const unsigned char SFX_COIN[12] = {2, 160, 148, 2, 88, 2, 0, 10, 0, 0, 10, 0};     /* square 660 Hz, sliding up */
static const unsigned char SFX_HIT[12] = {6, 160, 200, 0, 0, 0, 0, 20, 0, 0, 25, 0};       /* noise */
static short click[40];                           /* a click: 20 samples up, 20 down, fading, built once in init */

/* ---- 1. THE GAME: a square collects dots for 20 seconds (title, round, result) ----------------------------------------- */
enum { TITLE, PLAY, OVER };
static int mode = TITLE, px, py, dot_x, dot_y, score, best, ticks;

static void put_dot(void) { dot_x = rndi(W - S); dot_y = CH + 2 + rndi(H - CH - S - 2); }

static void new_round(void) { px = W / 2; py = H / 2; score = 0; ticks = 20 * 30; put_dot(); mode = PLAY; }

static void update_game(void) {
    if (mode != PLAY) {                           /* title and result: A starts a round */
        if (btnp(BTN_A, -1, 0)) new_round();
        return;
    }
    int sp = (W / 60 > 2 ? W / 60 : 2) * (btn(BTN_B) ? 2 : 1);      /* B dashes */
    if (btn(BTN_LEFT)) px -= sp;
    if (btn(BTN_RIGHT)) px += sp;
    if (btn(BTN_UP)) py -= sp;
    if (btn(BTN_DOWN)) py += sp;
    px = px < 0 ? 0 : px > W - S ? W - S : px;
    py = py < CH + 2 ? CH + 2 : py > H - S ? H - S : py;
    if (px < dot_x + S && dot_x < px + S && py < dot_y + S && dot_y < py + S) { score++; sfx(SFX_COIN); put_dot(); }
    if (--ticks <= 0) {
        mode = OVER; sfx(SFX_HIT);
        if (score > best) { best = score; save_put(0, &best, sizeof best); }   /* write the save only when the value changes */
    }
}

static void draw_game(void) {
    char b[64], *p;
    if (mode == TITLE) {
        font(2); center("WASM STARTER", H / 5); font(0);
        center("A start   B dash", H / 2);
        center("open a .memo file: viewer", H / 2 + CH + 2);
        return;
    }
    rectfill_wh(px, py, S, S);                    /* the player: a solid square, the dot: an outline */
    rect_wh(dot_x, dot_y, S, S);
    p = put_str(b, "score "); p = put_int(p, score); p = put_str(p, "  best "); p = put_int(p, best);
    p = put_str(p, "  time "); p = put_int(p, (ticks + 29) / 30); *p = 0;
    print(b, 2, 1);
    line(0, CH, W - 1, CH);
    if (mode == OVER) {                           /* a paper box behind text that sits over moving art */
        color(0); rectfill_wh(W / 4, H / 2 - CH, W / 2, 3 * CH); color(7); rect_wh(W / 4, H / 2 - CH, W / 2, 3 * CH);
        center("GAME OVER", H / 2 - CH + 4); center("A again", H / 2 + 4);
    }
}

/* ---- 2. THE DATA CART: a viewer for a user's .memo file --------------------------------------------------------------- */
static unsigned char file[BUF_MAX];               /* the console writes the file here; cart_buffer says where */
static int file_len, have_file, hex_mode, scroll, nrows;

static int hex_per_row(void) { int n = (cols - 5) / 3; return n < 1 ? 1 : n > 16 ? 16 : n; }

static int text_row_end(int from) {               /* the first byte after the text row that starts at `from` */
    int i = from;
    while (i < file_len && i - from < cols) { if (file[i++] == '\n') break; }
    return i;
}

static void count_rows(void) {
    if (hex_mode) { nrows = (file_len + hex_per_row() - 1) / hex_per_row(); return; }
    nrows = 0;
    for (int i = 0; i < file_len; i = text_row_end(i)) nrows++;
}

static void store(void) {                         /* this file's own save: mode and scroll */
    unsigned char s[3] = {(unsigned char)hex_mode, (unsigned char)scroll, (unsigned char)(scroll >> 8)};
    save_put(0, s, 3);
}

TC_EXPORT("cart_file") int cart_file(int kind) { return kind != 0; }        /* kind = place in `opens`; 0 accepts "memo", the only one */

TC_EXPORT("cart_buffer") unsigned char *cart_buffer(int len) { return len >= 0 && len <= BUF_MAX ? file : 0; }   /* 0 = does not fit */

TC_EXPORT("cart_start") int cart_start(int len) {
    unsigned char s[3] = {0, 0, 0};
    layout(); file_len = len; have_file = 1;
    if (save_get(0, s, 3) == 0) { hex_mode = s[0] == 1; scroll = s[1] | s[2] << 8; }   /* come back to where the user stopped */
    count_rows();
    return 0;                                     /* 0 = accepted */
}

static void update_view(void) {
    int vis = (H - CH - 2) / CH, old = scroll, old_mode = hex_mode;
    if (btnp(BTN_A, -1, 0)) { hex_mode = !hex_mode; scroll = 0; count_rows(); pcm_push(click, (int)sizeof click); }
    scroll += btnp(BTN_DOWN, 12, 2) - btnp(BTN_UP, 12, 2) + vis * (btnp(BTN_RIGHT, 12, 4) - btnp(BTN_LEFT, 12, 4));
    scroll = scroll > nrows - vis ? nrows - vis : scroll;
    scroll = scroll < 0 ? 0 : scroll;
    if (scroll != old || hex_mode != old_mode) store();
}

static void draw_view(void) {
    char b[96], *p = put_str(b, "memo ");
    int vis = (H - CH - 2) / CH, start = 0;
    p = put_int(p, file_len); p = put_str(p, " B  "); p = put_str(p, hex_mode ? "hex" : "text"); *p = 0;
    print(b, 2, 1);
    line(0, CH, W - 1, CH);
    if (!hex_mode) for (int r = 0; r < scroll; r++) start = text_row_end(start);
    for (int r = 0; r < vis && scroll + r < nrows; r++) {
        p = b;
        if (hex_mode) {
            int n = hex_per_row(), from = (scroll + r) * n;
            p = put_hex(p, from, 4); *p++ = ' ';
            for (int i = from; i < from + n && i < file_len; i++) { p = put_hex(p, file[i], 2); *p++ = ' '; }
        } else {
            int end = text_row_end(start);
            for (int i = start; i < end; i++) if (file[i] != '\n') *p++ = file[i] >= 32 && file[i] < 127 ? (char)file[i] : '.';
            start = end;
        }
        *p = 0;
        print(b, 2, CH + 3 + r * CH);
    }
}

/* ---- 3. THE PROGRAM: the three exports ----------------------------------------------------------------------------------- */
static void show_hints(void) {                    /* the strip under the screen: one label per button that cannot be guessed */
    hints_begin();
    if (have_file) { hint("a", "hex/text"); hint("ud", "scroll"); }
    else if (mode == PLAY) hint("b", "dash");
    else hint("a", mode == OVER ? "again" : "start");
    hints_show(0);
}

TC_EXPORT("init") void init(void) {
    layout();
    set_fps(30);
    for (int i = 0; i < 40; i++) click[i] = (short)((i < 20 ? 1 : -1) * (5000 - i % 20 * 240));
    save_get(0, &best, sizeof best);              /* the program's own save; a data cart has another one (zeros here: not used) */
}

TC_EXPORT("update") void update(void) {
    show_hints();
    if (have_file) update_view(); else update_game();
}

TC_EXPORT("draw") void draw(void) {
    cls(0); color(7);
    if (have_file) draw_view(); else draw_game();
}
