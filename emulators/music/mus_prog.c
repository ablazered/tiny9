/* MOD, XM and S3M player. Set cart layout: "T9MU", u32 module length, u16 notices length, u16 list length, module, notices, cart name list */
#include "../../engine/include/tc_api.h"
#include "mus.h"

enum { RATE = 22050, BUF_MAX = 512 * 1024, HEAD = 12 };

mu_state mu;

/* There is no libc. The compiler calls memset and memcpy for struct copies and zeroing. */
void *memset(void *d, int c, unsigned long n) { uint8_t *p = d; while (n--) *p++ = (uint8_t)c; return d; }
void *memcpy(void *d, const void *s, unsigned long n) { uint8_t *p = d; const uint8_t *q = s; while (n--) *p++ = *q++; return d; }
static uint8_t buf[BUF_MAX];
static uint32_t buf_len;
static int handed;

static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void text_copy(char *d, int cap, const uint8_t *s, uint32_t n) { uint32_t i = 0; for (; i < n && (int)i < cap - 1; i++) d[i] = (char)s[i]; d[i] = 0; }
static void say(const char *s) { int i = 0; while (s[i] && i < (int)sizeof mu.msg - 1) { mu.msg[i] = s[i]; i++; } mu.msg[i] = 0; }

/* scroller text: title, author, tracker, instrument names, source and license */
static void scroll_add(const char *s) {
    for (; *s && mu.scroll_len < MU_SCROLL_MAX - 1; s++) mu.scroll[mu.scroll_len++] = *s == '\n' ? ' ' : *s;
    mu.scroll[mu.scroll_len] = 0;
}
/* Line i of the notices, or "" if the line is missing. Line 0: cart name, 1: author, 2: source, 3: license, 4 and up: notes. */
static const char *note_line(int i, char *out, int cap) {
    const char *s = mu.notes;
    for (; i > 0 && *s; s++) if (*s == '\n') i--;
    int k = 0;
    if (i == 0) while (s[k] && s[k] != '\n' && k < cap - 1) { out[k] = s[k]; k++; }
    out[k] = 0;
    return out;
}
static void make_scroll(void) {
    char b[MU_NOTES_MAX];
    mu.scroll_len = 0;
    scroll_add(mu.mod.title[0] ? mu.mod.title : note_line(0, b, sizeof b));
    scroll_add("   ***   ");
    if (note_line(1, b, sizeof b)[0]) { scroll_add(b); scroll_add("   ***   "); }
    for (int i = 4; note_line(i, b, sizeof b)[0]; i++) { scroll_add(b); scroll_add("   ***   "); }
    for (int i = 1; i <= mu.mod.instruments && i <= MM_INS_MAX; i++) if (mu.mod.ins_name[i][0]) { scroll_add(mu.mod.ins_name[i]); scroll_add("  "); }
    scroll_add("   ***   ");
    if (mu.mod.tracker[0]) { scroll_add(mu.mod.tracker); scroll_add("   ***   "); }
    for (int i = 3; i >= 2; i--) if (note_line(i, b, sizeof b)[0]) { scroll_add(b); scroll_add("   ***   "); }
    scroll_add("        ");
}

static int take_body(uint32_t len, uint32_t *mod_off, uint32_t *mod_len) {
    mu.notes[0] = 0;
    if (len >= HEAD && buf[0] == 'T' && buf[1] == '9' && buf[2] == 'M' && buf[3] == 'U') {
        uint32_t ml = u32(buf + 4), nl = buf[8] | buf[9] << 8, ll = buf[10] | buf[11] << 8;
        if ((uint64_t)HEAD + ml + nl + ll > len) return -1;
        text_copy(mu.notes, MU_NOTES_MAX, buf + HEAD + ml, nl);
        const uint8_t *l = buf + HEAD + ml + nl;
        mu.nlist = 0;
        for (uint32_t i = 0, start = 0; i <= ll && mu.nlist < MU_LIST_MAX; i++) if (i == ll || l[i] == '\n') {
            if (i > start) text_copy(mu.list[mu.nlist++], MU_NAME_MAX + 1, l + start, i - start);
            start = i + 1;
        }
        *mod_off = HEAD; *mod_len = ml;
        return 0;
    }
    *mod_off = 0; *mod_len = len;
    return 0;
}

static void start_module(uint32_t len) {
    uint32_t off, ml;
    mu.loaded = mu.playing = mu.paused = 0;
    if (take_body(len, &off, &ml)) { say("This cart is damaged"); return; }
    if (mm_open(&mu.mod, buf + off, ml)) { say(mm_error()); return; }
    mt_build(&mu.tl, &mu.mod, RATE, mu.cells);
    mu.cells_pat = -1; mu.cur = 0; mu.last_row = -1; mu.ch0 = 0; mu.pos = 0;
    for (int c = 0; c < MM_CH_MAX; c++) mu.lev[c] = mu.peak[c] = mu.last_ins[c] = 0;
    make_scroll();
    if (music_module(buf + off, (int)ml, 0)) { music_error(mu.msg, (int)sizeof mu.msg - 1); return; }
    mu.loaded = mu.playing = 1;
    mu.msg[0] = 0;
}

/* Music stops before the first read, so an entry that cannot be read leaves no module playing. */
static int load_entry(int i) {
    uint8_t head[HEAD];
    music_stop(0);
    if (data_read(mu.list[i], 0, head, HEAD) != HEAD || head[0] != 'T' || head[1] != '9' || head[2] != 'M' || head[3] != 'U') return -1;
    uint64_t total = (uint64_t)HEAD + u32(head + 4) + (head[8] | head[9] << 8) + (head[10] | head[11] << 8);
    if (total > BUF_MAX) return -1;
    int n = data_read(mu.list[i], 0, buf, (int)total);
    if (n != (int)total) { mu.loaded = mu.playing = 0; say("A module of the set cannot be read"); return -1; }
    char keep[MU_LIST_MAX][MU_NAME_MAX + 1];
    int kept = mu.nlist;
    for (int k = 0; k < kept; k++) for (int j = 0; j <= MU_NAME_MAX; j++) keep[k][j] = mu.list[k][j];
    buf_len = (uint32_t)n;
    start_module(buf_len);
    if (!mu.nlist) { mu.nlist = kept; for (int k = 0; k < kept; k++) for (int j = 0; j <= MU_NAME_MAX; j++) mu.list[k][j] = keep[k][j]; }
    mu.at = i;
    return 0;
}

static void step(int dir) {
    if (mu.nlist < 1) return;
    int i = mu.at < 0 ? (dir > 0 ? -1 : 0) : mu.at;
    for (int tries = 0; tries < mu.nlist; tries++) {
        i = (i + dir + mu.nlist) % mu.nlist;
        if (!load_entry(i)) return;
    }
    say("No other module of the set can be read");
}

static void find_self(void) {
    mu.at = -1;
    for (int i = 0; i < mu.nlist; i++) {
        const char *a = mu.list[i], *b = mu.notes;
        int k = 0;
        while (a[k] && a[k] == b[k]) k++;
        if (!a[k] && (b[k] == '\n' || !b[k])) { mu.at = i; return; }
    }
}

TC_EXPORT("cart_file") int cart_file(int kind) { return kind < 0 || kind > 2; }

TC_EXPORT("cart_buffer") unsigned char *cart_buffer(int len) { if (len <= 0 || len >= BUF_MAX) return 0; handed = 1; return buf; }

TC_EXPORT("cart_start") int cart_start(int len) {
    if (len <= 0 || len >= BUF_MAX) return 1;
    buf_len = (uint32_t)len;
    return 0;
}

static int started;
static void first_start(void) {
    started = 1;
    if (!buf_len) { say("Open a .mod, .xm or .s3m file"); return; }
    if (!handed && data_read("", 0, buf, (int)buf_len) != (int)buf_len) { say("The cart cannot be read"); return; }
    start_module(buf_len);
    find_self();
}

static void levels(void) {
    const mm_module *m = &mu.mod;
    for (int c = 0; c < m->channels; c++) { mu.lev[c] -= mu.lev[c] / 10 + 24; if (mu.lev[c] < 0) mu.lev[c] = 0; if (mu.peak[c] > mu.lev[c]) mu.peak[c] -= 48; if (mu.peak[c] < mu.lev[c]) mu.peak[c] = mu.lev[c]; }
    int now = mt_find(&mu.tl, mu.pos);
    if (mu.last_row < 0 || now < mu.last_row) mu.last_row = now - 1;
    if (now - mu.last_row > 8) mu.last_row = now - 8;
    for (int r = mu.last_row + 1; r <= now; r++) {
        const mt_row *e = &mu.tl.rows[r];
        int pat = m->seq[e->seq];
        if (pat != mu.cells_pat) { mu.cells_rows = mm_pattern(m, pat, mu.cells); mu.cells_pat = pat; }
        for (int c = 0; c < m->channels; c++) {
            const mm_cell *n = &mu.cells[e->row * m->channels + c];
            int v = -1;
            if (n->ins) mu.last_ins[c] = n->ins;
            if (n->key == MM_KEY_OFF || n->key == MM_KEY_CUT) { mu.lev[c] /= 4; continue; }
            if (n->key) v = mu.last_ins[c] <= MM_INS_MAX ? m->ins_vol[mu.last_ins[c]] : 64;
            if (n->vol >= 0x10 && n->vol <= 0x50) v = n->vol - 0x10;
            if (m->format != MM_S3M && n->fx == 0xC) v = n->param > 64 ? 64 : n->param;
            if (v >= 0) { mu.lev[c] = v * 256; if (mu.peak[c] < mu.lev[c]) mu.peak[c] = mu.lev[c]; }
        }
    }
    mu.last_row = now;
    mu.cur = now;
    const mt_row *e = &mu.tl.rows[now];
    int pat = m->seq[e->seq];
    if (pat != mu.cells_pat) { mu.cells_rows = mm_pattern(m, pat, mu.cells); mu.cells_pat = pat; }
}

static void show_hints(void) {
    hints_begin();
    if (mu.loaded) hint("a", mu.paused ? "play" : mu.playing ? "pause" : "play");
    if (mu.nlist > 1) hint("lr", "module");
    if (mu.loaded && mu.mod.channels > mu_visible_channels()) hint("ud", "channels");
    hint("b", "back");
    hints_show(0);
}

TC_EXPORT("init") void init(void) { set_fps(30); }

TC_EXPORT("update") void update(void) {
    if (!started) first_start();
    show_hints();
    if (btnp(BTN_B, -1, 0)) { music_stop(0); exit(); return; }
    if (btnp(BTN_RIGHT, -1, 0)) step(1);
    if (btnp(BTN_LEFT, -1, 0)) step(-1);
    if (!mu.loaded) return;
    int vis = mu_visible_channels(), max0 = mu.mod.channels - vis;
    mu.ch0 += btnp(BTN_DOWN, 12, 3) - btnp(BTN_UP, 12, 3);
    mu.ch0 = mu.ch0 > max0 ? max0 : mu.ch0 < 0 ? 0 : mu.ch0;
    if (btnp(BTN_A, -1, 0)) {
        if (mu.playing) mu.paused = music_pause(!mu.paused);
        else if (!music_module(mu.mod.b, (int)mu.mod.len, 0)) { mu.playing = 1; mu.paused = 0; mu.last_row = -1; }
    }
    if (mu.playing && !music_playing()) {
        if (mu.nlist > 1) { step(1); return; }
        if (!music_module(mu.mod.b, (int)mu.mod.len, 0)) mu.last_row = -1; else mu.playing = 0;
    }
    if (mu.playing) mu.pos = (uint32_t)((uint64_t)music_pos() * RATE / 1000);
    levels();
}

TC_EXPORT("draw") void draw(void) { mu_draw(); }
