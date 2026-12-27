#include "help.h"

static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }

static tc_help_text staged, cur;
static tc_about_info about_staged, about_cur;
static int diff_called;                 /* The Difficulty row is shown: the source contains `difficulty(` or the program has called difficulty(). */
static char cart_controls[TC_CART_CONTROLS_MAX + 1];

static int whole(const uint8_t *s, int n) {
    int i = n;
    while (i > 0 && (s[i - 1] & 0xC0) == 0x80) i--;
    if (i == 0) return n;
    uint8_t c = s[i - 1];
    int need = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    return i - 1 + need > n ? i - 1 : n;
}

static int fit(const uint8_t *s, int n, int cap) { return n <= cap ? n : whole(s, cap); }

static void put_text(char *dst, int cap, const tc_cart_text *src) {
    int n = fit(src->p, src->n, cap);
    if (n) memcpy(dst, src->p, (size_t)n);
    dst[n] = 0;
}

void tc_help_from_header(tc_help_text *t, const tc_cart_info *ci) {
    memset(t, 0, sizeof *t);
    put_text(t->how, TC_CART_HOW_MAX, &ci->how);
    put_text(t->controls, TC_CART_CONTROLS_MAX, &ci->controls);
    put_text(t->diff, TC_CART_DIFF_MAX, &ci->difficulty);
    put_text(t->made, TC_CART_MADE_MAX, &ci->made_with);
    if (ci->hints) memcpy(t->hints, "yes", 4);
}

void tc_help_stage_hints(int on) { memcpy(staged.hints, on ? "yes" : "", 4); }

void tc_help_stage(const tc_cart_info *ci) {
    memset(&about_staged, 0, sizeof about_staged);
    if (ci) {
        tc_help_from_header(&staged, ci);
        memcpy(about_staged.name, ci->name, sizeof about_staged.name);
        memcpy(about_staged.shelf, ci->shelf, sizeof about_staged.shelf);
        about_staged.version = ci->version;
        about_staged.size = ci->total_len;
        about_staged.min_engine = ci->min_engine;
        about_staged.type = ci->type;
    } else memset(&staged, 0, sizeof staged);
}

enum { HEAD_MAX = 4096 };

typedef struct { const char *name; char *dst; int cap; uint8_t bit; } field_t;
enum { FIELDS = 7 };

static int key_len(const char *s, int n) {
    int i = 0;
    while (i < n && (((s[i] | 0x20) >= 'a' && (s[i] | 0x20) <= 'z') || (i > 0 && (s[i] == '-' || s[i] == '.')))) i++;
    return i > 0 && i < n && s[i] == ':' ? i : 0;
}

static field_t *find_field(field_t *f, const char *s, int n) {
    for (int k = 0; k < FIELDS; k++) {
        if ((int)slen(f[k].name) != n) continue;
        int same = 1;
        for (int i = 0; i < n; i++) same &= (s[i] | 0x20) == f[k].name[i];
        if (same) return &f[k];
    }
    return NULL;
}

static void add_line(tc_help_text *t, const field_t *f, const char *s, int n) {
    int at = (int)slen(f->dst);
    if (at > 0 && at < f->cap) f->dst[at++] = '\n';
    for (int i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (at >= f->cap) { t->cut |= f->bit; at = whole((const uint8_t *)f->dst, at); break; }
        f->dst[at++] = c < 0x20 || c == 0x7f ? ' ' : (char)c;
    }
    f->dst[at] = 0;
}

static void parse_head(tc_help_text *t, const char *src, uint32_t len) {
    field_t f[FIELDS] = { {"how", t->how, TC_CART_HOW_MAX, TC_HELP_HOW},
                          {"controls", t->controls, TC_CART_CONTROLS_MAX, TC_HELP_CONTROLS}, {"difficulty", t->diff, TC_CART_DIFF_MAX, TC_HELP_DIFF},
                          {"made-with", t->made, TC_CART_MADE_MAX, TC_HELP_MADE}, {"hints", t->hints, (int)sizeof t->hints - 1, TC_HELP_HINTS},
                          {"shelf", t->shelf, TC_CART_SHELF_MAX, TC_HELP_SHELF}, {"screen", t->want_screen, (int)sizeof t->want_screen - 1, TC_HELP_SCREEN} };
    const field_t *open = NULL;
    uint32_t pos = 0, end = len < HEAD_MAX ? len : HEAD_MAX;
    while (pos < end) {
        uint32_t a = pos;
        while (pos < end && src[pos] != '\n') pos++;
        uint32_t b = pos++;
        while (a < b && (src[a] == ' ' || src[a] == '\t')) a++;
        while (b > a && (src[b - 1] == '\r' || src[b - 1] == ' ' || src[b - 1] == '\t')) b--;
        if (a == b) { open = NULL; continue; }
        if (b - a < 2 || src[a] != '-' || src[a + 1] != '-') break;
        const char *line = src + a + 2;
        int n = (int)(b - a - 2), ind = 0;
        if (n > 0 && line[0] == '[') break;                                   /* A Lua long comment is not a header. */
        while (ind < n && (line[ind] == ' ' || line[ind] == '\t')) ind++;
        int k = open && ind >= 2 ? 0 : key_len(line + ind, n - ind);   /* An indented line continues the open field, even if the line looks like `Word: ...`. */
        if (k) {
            field_t *fld = find_field(f, line + ind, k);
            const char *text = line + ind + k + 1;
            while (text < src + b && (*text == ' ' || *text == '\t')) text++;
            open = fld && !fld->dst[0] ? fld : NULL;
            if (open) add_line(t, open, text, (int)(src + b - text));
        } else if (open && ind >= 2) {
            add_line(t, open, line + ind, n - ind);
        } else open = NULL;
    }
}

/* `-- difficulty: easy, normal  hard` (commas, spaces and line breaks alike separate names) -> the record's form; a list the cart would refuse is dropped and recorded */
static void diff_normalize(tc_help_text *t) {
    int at = 0, gap = 0;
    if (t->cut & TC_HELP_DIFF) { t->diff[0] = 0; return; }       /* A list longer than the record is dropped because a truncated list is wrong. */
    for (int i = 0; t->diff[i]; i++) {
        char c = t->diff[i];
        if (c == ' ' || c == ',' || c == '\n') { gap = at > 0; continue; }
        if (gap) t->diff[at++] = ' ';
        gap = 0;
        t->diff[at++] = c;
    }
    t->diff[at] = 0;
    if (at && !tc_cart_difficulty_shape((const uint8_t *)t->diff, (uint32_t)at)) { t->diff[0] = 0; t->cut |= TC_HELP_DIFF; }
}

/* Text longer than the record is dropped because a truncated name is misleading. */
static void made_normalize(tc_help_text *t) {
    if (t->cut & TC_HELP_MADE) { t->made[0] = 0; return; }
    for (int i = 0; t->made[i]; i++) if (t->made[i] == '\n') t->made[i] = ' ';
    int n = slen(t->made);
    while (n > 0 && t->made[n - 1] == ' ') t->made[--n] = 0;
}

/* `-- shelf: Game Boy` is one line, trimmed; a name longer than the record is dropped (a cut name would be another shelf) and recorded */
static void shelf_normalize(tc_help_text *t) {
    if (t->cut & TC_HELP_SHELF) { t->shelf[0] = 0; return; }
    for (int i = 0; t->shelf[i]; i++) if (t->shelf[i] == '\n') t->shelf[i] = ' ';
    int n = slen(t->shelf);
    while (n > 0 && t->shelf[n - 1] == ' ') t->shelf[--n] = 0;
}

/* `-- hints: yes` declares the zone; any other text is no declaration */
static void hints_normalize(tc_help_text *t) {
    int yes = !(t->cut & TC_HELP_HINTS) && t->hints[0] == 'y' && t->hints[1] == 'e' && t->hints[2] == 's' && !t->hints[3];
    memcpy(t->hints, yes ? "yes" : "", 4);
    t->cut &= (uint8_t)~TC_HELP_HINTS;
}

/* `-- screen: 400x240` is two numbers of 1..65535 around an `x`, `-- screen: min 400x240` the same after `min ` (the smallest screen the program runs on); any other text is no declaration (the same rule as pack.py) */
static void screen_normalize(tc_help_text *t) {
    unsigned long v[2] = { 0, 0 };
    int part = 0, ok = !(t->cut & TC_HELP_SCREEN);
    const char *s = t->want_screen;
    if (s[0] == 'm' && s[1] == 'i' && s[2] == 'n' && s[3] == ' ') s += 4;
    for (; ok && *s; s++) {
        if (*s >= '0' && *s <= '9') v[part] = v[part] * 10 + (unsigned long)(*s - '0');
        else if (*s == 'x' && part == 0) part = 1;
        else ok = 0;
        if (v[part] > 65535) ok = 0;
    }
    if (!ok || part != 1 || !v[0] || !v[1]) t->want_screen[0] = 0;
    t->cut &= (uint8_t)~TC_HELP_SCREEN;
}

void tc_help_from_source(tc_help_text *t, const char *src, uint32_t len) {
    memset(t, 0, sizeof *t);
    parse_head(t, src, len);
    diff_normalize(t);
    made_normalize(t);
    shelf_normalize(t);
    hints_normalize(t);
    screen_normalize(t);
}

void tc_help_begin(const char *src, uint32_t len) {
    cur = staged;
    about_cur = about_staged;
    memset(&staged, 0, sizeof staged);
    memset(&about_staged, 0, sizeof about_staged);
    if (src) { parse_head(&cur, src, len); diff_normalize(&cur); made_normalize(&cur); shelf_normalize(&cur); hints_normalize(&cur); screen_normalize(&cur); }
    diff_called = 0;
    tc_help_scan(src, len);
    memcpy(cart_controls, cur.controls, sizeof cart_controls);
}

void tc_help_scan(const char *src, uint32_t len) {
    static const char call[] = "difficulty(";
    for (uint32_t i = 0; src && !diff_called && i + sizeof call - 1 <= len; i++) {
        uint32_t k = 0;
        while (k < sizeof call - 1 && src[i + k] == call[k]) k++;
        diff_called = k == sizeof call - 1;
    }
}

const tc_help_text *tc_help_running(void) { return &cur; }
const tc_about_info *tc_about_running(void) { return &about_cur; }

int tc_help_present(void) { return (cur.how[0] ? TC_HELP_HOW : 0) | (cur.controls[0] ? TC_HELP_CONTROLS : 0); }

void tc_help_set_how(const char *text) {
    const int n = fit((const uint8_t *)text, (int)slen(text), TC_CART_HOW_MAX);
    memcpy(cur.how, text, (size_t)n);
    cur.how[n] = 0;
}
void tc_help_set_controls(const char *text) {
    if (!text) { memcpy(cur.controls, cart_controls, sizeof cur.controls); return; }
    int n = fit((const uint8_t *)text, (int)slen(text), TC_CART_CONTROLS_MAX);
    if (n < (int)slen(text)) cur.cut |= TC_HELP_CONTROLS;
    memcpy(cur.controls, text, (size_t)n);
    cur.controls[n] = 0;
}

enum { IC_NONE, IC_A, IC_B, IC_X, IC_Y, IC_LEFT, IC_RIGHT, IC_UP, IC_DOWN, IC_LR, IC_UD, IC_DPAD };

static int icon_of(uint32_t cp) {
    switch (cp) {
    case 0x24B6: return IC_A;
    case 0x24B7: return IC_B;
    case 0x24CD: return IC_X;
    case 0x24CE: return IC_Y;
    case 0x2190: return IC_LEFT;
    case 0x2192: return IC_RIGHT;
    case 0x2191: return IC_UP;
    case 0x2193: return IC_DOWN;
    case 0x2194: return IC_LR;
    case 0x2195: return IC_UD;
    case 0x271A: return IC_DPAD;
    default: return IC_NONE;
    }
}

/* '#' is a cut-out pixel. Odd widths and heights keep the margins equal. */
typedef struct { int w, h; const char *rows[4][11]; } icon_letters;
static const icon_letters LETTERS[3] = {
    { 7, 7, { { "..###..", ".##.##.", "##...##", "#######", "##...##", "##...##", "##...##" },
              { "######.", "##...##", "##...##", "######.", "##...##", "##...##", "######." },
              { "##...##", "##...##", ".##.##.", "..###..", ".##.##.", "##...##", "##...##" },
              { "##...##", "##...##", ".##.##.", "..###..", "..###..", "..###..", "..###.." } } },
    { 7, 9, { { "..###..", ".##.##.", "##...##", "##...##", "#######", "##...##", "##...##", "##...##", "##...##" },
              { "######.", "##...##", "##...##", "##...##", "######.", "##...##", "##...##", "##...##", "######." },
              { "##...##", "##...##", ".##.##.", "..###..", "..###..", "..###..", ".##.##.", "##...##", "##...##" },
              { "##...##", "##...##", "##...##", ".##.##.", "..###..", "..###..", "..###..", "..###..", "..###.." } } },
    { 9, 11, { { "...###...", "..#####..", ".###.###.", "###...###", "###...###", "#########", "#########", "###...###", "###...###", "###...###", "###...###" },
               { "########.", "###...###", "###...###", "###...###", "########.", "########.", "###...###", "###...###", "###...###", "###...###", "########." },
               { "###...###", "###...###", ".###.###.", "..#####..", "...###...", "...###...", "...###...", "..#####..", ".###.###.", "###...###", "###...###" },
               { "###...###", "###...###", "###...###", ".###.###.", "..#####..", "...###...", "...###...", "...###...", "...###...", "...###...", "...###..." } } },
};

/* dir: 0 left, 1 right, 2 up, 3 down. a: half-height. d: depth, odd for equal margins. */
static void icon_tri(int dir, int cx, int cy, int a, int d) {
    for (int j = 0; j < d; j++) {
        int k = j < a ? j : a, off = j - d / 2;
        if (dir == 0) tc_rectfill(cx + off, cy - k, 1, 2 * k + 1);
        else if (dir == 1) tc_rectfill(cx - off, cy - k, 1, 2 * k + 1);
        else if (dir == 2) tc_rectfill(cx - k, cy + off, 2 * k + 1, 1);
        else tc_rectfill(cx - k, cy - off, 2 * k + 1, 1);
    }
}

static void icon_draw(int ic, int x, int y) {
    int was = 0;
    int cw = tc_font_w(), w = 2 * cw - 1, h = tc_font_h() - 1, cx = x + w / 2, cy = y + h / 2;
    if (ic == IC_DPAD) {
        int sz = (h < w ? h : w) | 1, t = sz / 3 | 1;
        if (sz > (h < w ? h : w)) sz -= 2;
        tc_rectfill(cx - t / 2, cy - sz / 2, t, sz);
        tc_rectfill(cx - sz / 2, cy - t / 2, sz, t);
        return;
    }
    tc_rectfill(x + 1, y, w - 2, 1);
    tc_rectfill(x, y + 1, w, h - 2);
    tc_rectfill(x + 1, y + h - 1, w - 2, 1);
    tc_swap_ink(&was);
    if (ic <= IC_Y) {
        int set = 2;
        while (set > 0 && (LETTERS[set].w > w - 2 || LETTERS[set].h > h - 2)) set--;
        const icon_letters *L = &LETTERS[set];
        int lx = x + (w - L->w) / 2, ly = y + (h - L->h) / 2;
        for (int r = 0; r < L->h; r++)
            for (int c = 0; c < L->w; c++)
                if (L->rows[ic - IC_A][r][c] == '#') tc_rectfill(lx + c, ly + r, 1, 1);
    } else if (ic <= IC_DOWN) {
        int a = (h - 3) / 2, d = (a + 1) | 1;
        icon_tri(ic - IC_LEFT, cx, cy, a, d);
    } else if (ic == IC_LR) {
        int a = (w - 5) / 2 < (h - 3) / 2 ? (w - 5) / 2 : (h - 3) / 2;
        icon_tri(0, cx - (a + 1) + (a + 1) / 2, cy, a, a + 1);
        icon_tri(1, cx + (a + 1) - (a + 1) / 2, cy, a, a + 1);
    } else {
        int a = (h - 5) / 2 < (w - 3) / 2 ? (h - 5) / 2 : (w - 3) / 2;
        icon_tri(2, cx, cy - (a + 1) + (a + 1) / 2, a, a + 1);
        icon_tri(3, cx, cy + (a + 1) - (a + 1) / 2, a, a + 1);
    }
    tc_swap_back(was);
}
int tc_icon_cell(uint32_t cp, int x, int y, int draw) {
    const int ic = icon_of(cp);
    if (ic && draw) icon_draw(ic, x, y);
    return ic != 0;
}

/* b is a button index 0..9 (BTN_*) or ICON_LR, ICON_UD, ICON_DPAD. START and SELECT are drawn as words. Returns the drawn width. */
int tc_button_icon(int b, int x, int y) {
    static const uint8_t of[13] = { IC_LEFT, IC_RIGHT, IC_UP, IC_DOWN, IC_A, IC_B, IC_X, IC_Y, IC_NONE, IC_NONE, IC_LR, IC_UD, IC_DPAD };
    if (b < 0 || b > 12) return 0;
    if (!of[b]) return tc_text(b == 8 ? "START" : "SELECT", x, y);
    icon_draw(of[b], x, y);
    return 2 * tc_font_w() - 1;
}

#include <stddef.h>
enum { LINE_MAX = 280, KEY_MAX = 40 };

typedef struct {
    int draw, scroll, vis, row;
    int x0, y0, cw, rh, cols;
} walk_t;

/* Returns the length in bytes of the next line of s[0..n) that fits in `cols` cells. *adv is the bytes to skip, including the break. */
static int line_len(const char *s, int n, int cols, int *adv) {
    int col = 0, i = 0, brk = -1;
    uint32_t prev = 0;
    while (i < n) {
        const char *q = s + i;
        uint32_t cp = tc_utf8_next(&q);
        int w = (int)(q - (s + i)), cw = tc_cells(cp);
        if (cp == '\n') { *adv = i + 1; return i; }
        if (cp != ' ' && prev && tc_break_ok(prev, cp)) brk = i;
        if (col > 0 && col + cw > cols) {
            int end = cp == ' ' ? i : brk >= 0 ? brk : i;
            *adv = end;
            while (*adv < n && s[*adv] == ' ') (*adv)++;
            if (*adv == 0) *adv = w;
            return end;
        }
        if (cp == ' ') brk = i;
        prev = cp;
        col += cw;
        i += w;
    }
    *adv = n;
    return n;
}

static void row_text(walk_t *w, int col, const char *s, int n) {
    if (w->draw && w->row >= w->scroll && w->row < w->scroll + w->vis && n > 0) {
        char buf[LINE_MAX];
        if (n > LINE_MAX - 1) n = tc_utf8_cut(s, LINE_MAX - 1);
        memcpy(buf, s, (size_t)n);
        buf[n] = 0;
        tc_text(buf, w->x0 + col * w->cw, w->y0 + (w->row - w->scroll) * w->rh);
    }
    w->row++;
}

static void paragraph(walk_t *w, int col, const char *s, int n) {
    int width = w->cols - col;
    while (n > 0) {
        int adv, l = line_len(s, n, width < 1 ? 1 : width, &adv);
        row_text(w, col, s, l);
        s += adv;
        n -= adv;
    }
}

/* ---- controls: `KEYS=action` entries ---- */
static int key_cells(const char *s, int n) {
    int c = 0;
    for (int i = 0; i < n;) { const char *q = s + i; uint32_t cp = tc_utf8_next(&q); c += icon_of(cp) ? 2 : 1; i = (int)(q - s); }
    return c;
}

static void row_key(walk_t *w, const char *s, int n) {
    if (w->draw && w->row >= w->scroll && w->row < w->scroll + w->vis) {
        int x = w->x0, y = w->y0 + (w->row - w->scroll) * w->rh;
        for (int i = 0; i < n;) {
            const char *q = s + i;
            uint32_t cp = tc_utf8_next(&q);
            int len = (int)(q - (s + i)), ic = icon_of(cp);
            if (ic) {
                icon_draw(ic, x, y);
                x += 2 * w->cw;
            } else {
                char one[8];
                memcpy(one, s + i, (size_t)len);
                one[len] = 0;
                tc_text(one, x, y);
                x += w->cw;
            }
            i += len;
        }
    }
    w->row++;
}

static const struct { const char *name; const char *icon; } KEYS[] = {
    {"left", "\xe2\x86\x90"}, {"right", "\xe2\x86\x92"}, {"up", "\xe2\x86\x91"}, {"down", "\xe2\x86\x93"},
    {"dpad", "\xe2\x9c\x9a"},
    {"a", "\xe2\x92\xb6"}, {"b", "\xe2\x92\xb7"}, {"x", "\xe2\x93\x8d"}, {"y", "\xe2\x93\x8e"},
    {"start", "START"}, {"select", "SELECT"},
};

static int is_sep(char c) { return c == ' ' || c == ',' || c == ';' || c == '\n'; }

static const char *parse_keys(const char *p, char *key) {
    int k = 0;
    for (;;) {
        int n = 0;
        while (p[n] && ((p[n] | 0x20) >= 'a' && (p[n] | 0x20) <= 'z')) n++;
        int found = -1;
        for (int i = 0; i < (int)(sizeof KEYS / sizeof KEYS[0]); i++) {
            if ((int)slen(KEYS[i].name) != n) continue;
            int same = 1;
            for (int j = 0; j < n; j++) same &= (p[j] | 0x20) == KEYS[i].name[j];
            if (same) found = i;
        }
        if (found < 0) return NULL;
        int l = (int)slen(KEYS[found].icon);
        if (k + l + 1 >= KEY_MAX) return NULL;
        memcpy(key + k, KEYS[found].icon, (size_t)l);
        k += l;
        p += n;
        if (*p == '/' || *p == '+') { key[k++] = *p++; continue; }
        if (*p != '=') return NULL;
        key[k] = 0;
        return p + 1;
    }
}

typedef struct { char key[KEY_MAX]; const char *text; int n; } entry_t;

static int next_entry(const char **pp, entry_t *e) {
    const char *p = *pp;
    while (*p && is_sep(*p)) p++;
    if (!*p) return 0;
    e->key[0] = 0;
    const char *t = parse_keys(p, e->key);
    if (!t) { e->key[0] = 0; t = p; }
    e->text = t;
    const char *q = t;
    char scratch[KEY_MAX];
    for (; *q && *q != ';' && *q != '\n'; q++) {
        if ((*q == ' ' || *q == ',') && e->key[0]) {         /* Only an entry with a key ends at a space or comma before the next KEY=. */
            const char *r = q;
            while (*r == ' ' || *r == ',') r++;
            if (parse_keys(r, scratch)) break;
        }
    }
    e->n = (int)(q - t);
    while (e->n > 0 && (e->text[e->n - 1] == ' ' || e->text[e->n - 1] == ',')) e->n--;
    while (e->n > 0 && *e->text == ' ') { e->text++; e->n--; }
    *pp = q;
    return 1;
}

static void controls_rows(walk_t *w, const char *text) {
    entry_t e;
    const char *p = text;
    int kw = 0;
    while (next_entry(&p, &e)) { int c = key_cells(e.key, (int)slen(e.key)); kw = c > kw ? c : kw; }
    if (kw > w->cols / 2) kw = w->cols / 2;
    p = text;
    while (next_entry(&p, &e)) {
        int col = kw ? kw + 1 : 0, first = w->row;
        paragraph(w, col, e.text, e.n);
        if (w->row == first) w->row++;
        if (e.key[0] && w->draw) {
            int save = w->row;
            w->row = first;
            row_key(w, e.key, (int)slen(e.key));
            w->row = save;
        }
    }
}

/* ---- how: a list of short items, one per line (at most TC_HELP_ITEM_WORDS words; `tiny9 check` warns above) ---- */
static void how_rows(walk_t *w, const char *s, int n) {
    for (int i = 0; i < n;) {
        int l = i;
        while (i < n && s[i] != '\n') i++;
        const char *t = s + l;
        if (i == l) { i++; continue; }
        int len = i - l, col = 2, first = w->row;
        const char *q = t;
        uint32_t cp = len > 0 ? tc_utf8_next(&q) : 0;
        int lead = (int)(q - t), mark = 0;               /* mark: 1 icon key, 2 bullet, 0 the first glyph of the item is the marker. */
        if (icon_of(cp)) { mark = 1; col = 3; }
        else if (cp < 0x80 || cp >= 0x400) mark = 2;
        if (mark != 2) { t += lead; len -= lead; while (len > 0 && *t == ' ') { t++; len--; } }
        paragraph(w, col, t, len);
        if (w->row == first) w->row++;
        if (w->draw) {
            int save = w->row;
            w->row = first;
            if (mark == 1) row_key(w, s + l, lead);
            else row_text(w, 0, mark == 2 ? "\xe2\x80\xa2" : s + l, mark == 2 ? 3 : lead);
            w->row = save;
        }
        i++;
    }
}

/* A line "KEY\tTEXT" is a row with a key. */
static void plain_rows(walk_t *w, const char *s) {
    int kw = 0;
    for (const char *p = s; *p; p++) {
        const char *l = p;
        while (*p && *p != '\n' && *p != '\t') p++;
        if (*p == '\t') { const int c = key_cells(l, (int)(p - l)); kw = c > kw ? c : kw; while (*p && *p != '\n') p++; }
        if (!*p) break;
    }
    for (const char *p = s; *p;) {
        const char *l = p, *tab = NULL;
        for (; *p && *p != '\n'; p++) if (*p == '\t' && !tab) tab = p;
        const int first = w->row;
        const char *t = tab ? tab + 1 : l;
        paragraph(w, tab ? kw + 1 : 0, t, (int)(p - t));
        if (w->row == first) w->row++;
        if (tab) { const int save = w->row; w->row = first; row_key(w, l, (int)(tab - l)); w->row = save; }
        if (*p) p++;
    }
}

static void body(walk_t *w, const tc_help_text *t, int gap, const char *plain) {
    int any = 0;
    if (plain) { plain_rows(w, plain); return; }
    if (t->controls[0]) { controls_rows(w, t->controls); any = 1; }
    if (t->how[0]) { if (any && gap) w->row++; how_rows(w, t->how, (int)slen(t->how)); any = 1; }
    if (!any) paragraph(w, 0, tr(S_NO_HELP, 1), (int)slen(tr(S_NO_HELP, 1)));
}

static int text_screen(const char *title, const char *mark, const tc_help_text *t, const char *plain, int scroll, int *page) {
    uint8_t saved[offsetof(tc_state_t, fb)];
    memcpy(saved, &tc, sizeof saved);
    const int W = tc_width(), H = tc_height();
    tc_camera(0, 0);
    tc_clip_reset();
    tc_fillp(0);
    tc_fillp_opaque(0);
    tc_fillp_skip((const uint8_t[8]){0});
    tc_font(H >= 120 ? 1 : 0);
    walk_t w = { .cw = tc_font_w(), .rh = tc_font_h() };
    int bar = w.rh + 2, margin = W >= 160 ? 6 : 2;
    w.x0 = margin;
    w.y0 = bar + (H >= 120 ? 4 : 1);
    w.cols = (W - 2 * margin) / w.cw;
    w.vis = (H - w.y0) / w.rh;
    int gap = H >= 120;
    w.draw = 0;
    body(&w, t, gap, plain);
    int total = w.row, max = total > w.vis ? total - w.vis : 0;
    w.scroll = scroll < 0 ? 0 : scroll > max ? max : scroll;
    w.row = 0;
    w.draw = 1;
    tc_color(0);
    tc_rectfill(0, 0, W, H);
    tc_color(1);
    body(&w, t, gap, plain);
    tc_rectfill(0, 0, W, bar);
    tc_color(0);
    tc_text(title, margin, 1);
    if (mark) tc_text(mark, W - margin - tc_text_width(mark), 1);
    else if (max) {
        tc_text(w.scroll > 0 ? "\xe2\x96\xb2" : " ", W - margin - 2 * w.cw, 1);
        tc_text(w.scroll < max ? "\xe2\x96\xbc" : " ", W - margin - w.cw, 1);
    }
    if (page) *page = w.vis;
    memcpy(&tc, saved, sizeof saved);
    return max;
}

int tc_help_draw(const tc_help_text *t, int scroll, int *page) { return text_screen(tr(S_HOWTO, 1), NULL, t, NULL, scroll, page); }
int tc_text_window(const char *title, const char *text, int scroll) { return text_screen(title, NULL, NULL, text, scroll, NULL); }

__attribute__((weak)) uint32_t tc_store_room(void) { return 0; }   /* Default for builds without a store: no room for installs. */

enum { ABOUT_PAGES = 2 };
static int about_open, about_page, about_scroll, about_max, about_rows;

typedef struct { char *p; int at, cap; } sbuf;

static void sb_str(sbuf *b, const char *s) {
    int n = (int)slen(s), room = b->cap - 1 - b->at;
    if (n > room) n = tc_utf8_cut(s, room);
    memcpy(b->p + b->at, s, (size_t)n);
    b->at += n;
    b->p[b->at] = 0;
}

static void sb_num(sbuf *b, uint32_t v) {
    char t[11];
    int n = 0;
    do t[n++] = (char)('0' + v % 10); while ((v /= 10) && n < 10);
    while (n--) { if (b->at < b->cap - 1) b->p[b->at++] = t[n]; }
    b->p[b->at] = 0;
}

static void sb_size(sbuf *b, uint32_t n) {
    uint32_t unit = n < 1024 ? 1 : n < 1048576 ? 1024 : 1048576;
    sb_num(b, n / unit);
    if (unit > 1) { sb_str(b, tr(S_DECIMAL, 1)); sb_num(b, (uint32_t)((uint64_t)(n % unit) * 10 / unit)); }
    sb_str(b, " ");
    sb_str(b, tr(unit == 1 ? S_UNIT_B : unit == 1024 ? S_UNIT_KB : S_UNIT_MB, 1));
}

static void sb_row(sbuf *b, int label) { sb_str(b, tr(label, tc_width() >= 200)); sb_str(b, tr(S_COLON, 1)); }

static const char *shelf_shown(const char *tag) {
    static const char *const own[][2] = { { "Featured", "Лучшее" }, { "Classics", "Классика" }, { "Examples", "Примеры" }, { "Music", "Музыка" } };
    for (unsigned i = 0; i < sizeof own / sizeof *own; i++) {
        int n = 0;                                                      /* Compared by hand: the bare WASM build has no libc. */
        while (tag[n] && tag[n] == own[i][0][n]) n++;
        if (tag[n] || own[i][0][n]) continue;
        const int row = lang == TC_LANG_RU ? -1 : tc_lang_shell_row(own[i][1]);
        return row < 0 ? own[i][1] : tc_lang_shell(lang, row);
    }
    return tag;
}

static void about_lines(int page, sbuf *b, const char **title) {
    const tc_about_info *a = tc_about_running();
    const tc_help_text *h = tc_help_running();
    if (page == 0) {
        *title = a->name[0] ? a->name : tc_program_id()[0] ? tc_program_id() : tr(S_ABOUT_GAME, 1);
        if (h->made[0]) { sb_row(b, S_MADE_WITH); sb_str(b, h->made); sb_str(b, "\n"); }
        if (a->version) { sb_row(b, S_VERSION); sb_num(b, a->version); sb_str(b, "\n"); }
        if (a->size) { sb_row(b, S_SIZE); sb_size(b, a->size); sb_str(b, "\n"); }
        if (a->type) {
            sb_row(b, S_PLATFORM);
            sb_str(b, a->type == TC_CART_WASM ? "WASM" : a->type == TC_CART_LUA ? "Lua" : "data");
            sb_str(b, "\n");
            if (a->shelf[0]) { sb_row(b, S_SHELF); sb_str(b, shelf_shown(a->shelf)); sb_str(b, "\n"); }
            sb_row(b, S_NEEDS_ENGINE);
            sb_num(b, a->min_engine);
        }
    } else {
        const tc_board *bd = tc_board_now();
        *title = tr(S_ABOUT_CONSOLE, tc_width() >= 200);
        sb_row(b, S_TINY9); sb_num(b, TC_ENGINE_VERSION); sb_str(b, "\n");
        sb_row(b, S_PROFILE); sb_str(b, bd->id); sb_str(b, " "); sb_num(b, bd->w); sb_str(b, "x"); sb_num(b, bd->h); sb_str(b, "\n");
        sb_row(b, S_FREE); sb_size(b, tc_store_room());
    }
}

static void about_paint(void) {
    char text[320], mark[8];
    sbuf b = { text, 0, sizeof text };
    const char *title;
    text[0] = 0;
    about_lines(about_page, &b, &title);
    mark[0] = (char)('1' + about_page); mark[1] = '/'; mark[2] = (char)('0' + ABOUT_PAGES); mark[3] = 0;
    about_max = text_screen(title, mark, NULL, text, about_scroll, &about_rows);
    if (about_scroll > about_max) about_scroll = about_max;
}
