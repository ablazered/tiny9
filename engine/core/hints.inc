__attribute__((weak)) int tc_host_battery_mv(void) { return -1; }

enum { BATT_SEGS = 4, BATT_ICON_W = 17, BATT_ICON_H = 7, BATT_TOAST_S = 4, BATT_REPEAT_S = 60, BATT_NEVER = -1, BATT_CHARGING = 101, BATT_LOW_AUDIO_PM = 708 };
static TC_STATE int batt_mv = -1;
static TC_STATE int64_t batt_toast_start = BATT_NEVER;

__attribute__((weak)) int tc_host_battery_charging(void) { return -1; }
static int battery_charging(void) {
    const tc_board *b = tc_board_now();
    const int c = tc_host_battery_charging();
    if (c >= 0) return b->batt_full_mv && c;
    return b->batt_full_mv && b->batt_charging_mv && batt_mv >= b->batt_charging_mv;
}

/* On a low battery the loudest output is 3 dB less, because of the speaker's peak current on a weak cell. */
static void battery_audio_cap(void) {
    int pm = tc_board_now()->audio_cap_pm;
    tc_audio_set_cap(tc_battery_low() ? pm * BATT_LOW_AUDIO_PM / 1000 : pm);
}

static void battery_poll(void) { batt_mv = tc_host_battery_mv(); battery_audio_cap(); }
static void battery_run_start(void) { batt_toast_start = BATT_NEVER; battery_poll(); }
static void battery_update(void) { if (frame_no % (uint32_t)fps == 0) battery_poll(); }

int tc_battery_percent(void) {
    const tc_board *b = tc_board_now();
    if (!b->batt_full_mv || batt_mv < 0 || battery_charging()) return -1;
    int v = batt_mv < b->batt_empty_mv ? b->batt_empty_mv : batt_mv > b->batt_full_mv ? b->batt_full_mv : batt_mv;
    return (v - b->batt_empty_mv) * 100 / (b->batt_full_mv - b->batt_empty_mv);
}

int tc_battery_charging(void) { return battery_charging(); }
static int battery_level(void) { return battery_charging() ? BATT_CHARGING : tc_battery_percent(); }

int tc_battery_low(void) { return tc_battery_percent() >= 0 && batt_mv <= tc_board_now()->batt_low_mv; }

static int battery_segments(int percent) { return (percent * BATT_SEGS + 99) / 100; }

static void battery_icon(int x, int y, int level, int hollow) {
    tc_color(1);
    tc_rect(x, y, BATT_ICON_W - 2, BATT_ICON_H);
    tc_rectfill(x + BATT_ICON_W - 2, y + 2, 2, BATT_ICON_H - 4);
    if (level == BATT_CHARGING) {
        tc_rectfill(x + 7, y + 2, 4, 1);
        tc_rectfill(x + 5, y + 3, 5, 1);
        tc_rectfill(x + 4, y + 4, 4, 1);
        return;
    }
    for (int i = 0; !hollow && i < battery_segments(level); i++) tc_rectfill(x + 2 + 3 * i, y + 2, 2, BATT_ICON_H - 4);
}

static int battery_toast_on(void) {
    if (!tc_battery_low()) { batt_toast_start = BATT_NEVER; return 0; }
    int64_t now = frame_no, f = fps;
    if (batt_toast_start == BATT_NEVER || now - batt_toast_start >= BATT_REPEAT_S * f) batt_toast_start = now;
    return now - batt_toast_start < BATT_TOAST_S * f;
}

__attribute__((weak)) const char *tc_run_error(void) { return NULL; }

enum { HINT_LABEL = 23, HINT_WORDS = 2, HINT_H = TC_HINTS_ZONE_H, HINT_SHOW_S = 4, HINT_IDLE_S = 6, HINT_GAP = 3 };
enum { HK_A, HK_B, HK_X, HK_Y, HK_LR, HK_UD, HK_DPAD, HK_LEFT, HK_RIGHT, HK_UP, HK_DOWN, HK_START, HK_SELECT, HK_COUNT };
static const char *const hint_key_name[HK_COUNT] = { "a", "b", "x", "y", "lr", "ud", "dpad", "left", "right", "up", "down", "start", "select" };
static const uint8_t hint_key_icon[HK_COUNT] = { IC_A, IC_B, IC_X, IC_Y, IC_LR, IC_UD, IC_DPAD, IC_LEFT, IC_RIGHT, IC_UP, IC_DOWN, IC_NONE, IC_NONE };

typedef struct { char label[HK_COUNT][HINT_LABEL + 1]; int flags; } hint_set;
static hint_set hint_cur, hint_new;
static TC_STATE int hints_on = 1;
static int hints_called;
static uint32_t hint_changed, hint_input;
static char hint_long[HINT_LABEL * 2 + 8];
#define hint_rows (tc_arena_blocks()->hint_rows)

static int hint_count(const hint_set *s) { int n = 0; for (int k = 0; k < HK_COUNT; k++) n += s->label[k][0] != 0; return n; }

static void hints_run_start(void) {
    memset(&hint_cur, 0, sizeof hint_cur);
    memset(&hint_new, 0, sizeof hint_new);
    hints_called = 0;
    hint_changed = hint_input = 0;
    hint_long[0] = 0;
}

void tc_hints_begin(void) { memset(&hint_new, 0, sizeof hint_new); }

int tc_hints_add(const char *key, const char *label) {
    int k = 0, n = 0;
    while (key[n]) n++;
    for (; k < HK_COUNT; k++) {
        const char *m = hint_key_name[k];
        int i = 0;
        while (i < n && m[i] && (key[i] | 0x20) == m[i]) i++;
        if (i == n && !m[i]) break;
    }
    if (k == HK_COUNT) return -1;
    while (*label == ' ') label++;
    int len = 0, words = 0, gap = 1;
    for (; label[len]; len++) {
        if (label[len] == ' ') { gap = 1; continue; }
        if (gap && ++words > HINT_WORDS) break;
        gap = 0;
    }
    int cut = label[len] != 0;
    if (len > HINT_LABEL) { len = HINT_LABEL; while (len > 0 && ((uint8_t)label[len] & 0xC0) == 0x80) len--; }
    while (len > 0 && label[len - 1] == ' ') len--;
    memcpy(hint_new.label[k], label, (size_t)len);
    hint_new.label[k][len] = 0;
    if (cut && !hint_long[0]) {
        int m = 0;
        while (label[m] && m < (int)sizeof hint_long - 1) m++;
        while (m > 0 && label[m] && ((uint8_t)label[m] & 0xC0) == 0x80) m--;
        memcpy(hint_long, label, (size_t)m);
        hint_long[m] = 0;
    }
    return 0;
}

void tc_hints_show(int flags) {
    hint_new.flags = flags & TC_HINTS_PIN;
    hints_called = 1;
    if (!memcmp(&hint_new, &hint_cur, sizeof hint_cur)) return;
    hint_cur = hint_new;
    hint_changed = frame_no;
}

int tc_hints_zone_logical(void) { return tc_help_running()->hints[0] && tc_phys_h() > HINT_H ? HINT_H : 0; }
int tc_hints_zone(void) { return tc_hints_zone_logical() * tc_scale(); }
int tc_hints_called(void) { return hints_called; }
const char *tc_hints_long(void) { return hint_long[0] ? hint_long : NULL; }
int tc_hints_enabled(void) { return hints_on; }
void tc_set_hints_enabled(int on) { hints_on = on != 0; tc_host_setting_store("hints", hints_on); }

int tc_hints_visible(void) {
    if (!tc_hints_zone() || !hints_on || !hint_count(&hint_cur)) return 0;
    uint32_t f = (uint32_t)fps;
    return (hint_cur.flags & TC_HINTS_PIN) || frame_no - hint_changed < HINT_SHOW_S * f || frame_no - hint_input >= HINT_IDLE_S * f;
}

static void hints_after_latch(void) {           /* This tc_btn call must not count as input use by the program. */
    uint32_t used = tc_input_used();
    if (tc_btn(TC_BTN_ALL)) hint_input = frame_no;
    tc_input_set_used(used);
}

static int hint_icon_w(int k) { return hint_key_icon[k] ? 2 * tc_font_w() - 1 : tc_text_width(k == HK_START ? "START" : "SELECT"); }

typedef struct { int color, cx, cy, font, step, icons, opaque, dither, mode, c0, c1, c2, c3; uint8_t pat[8], skip[8]; } pen_t;

static void pen_begin(pen_t *p, int w, int h) {
    *p = (pen_t){ tc.color, tc.cam_x, tc.cam_y, tc.font, tc.text_step, tc.icons, tc.opaque, tc.dither, tc.drawmode, tc.clip_x0, tc.clip_y0, tc.clip_x1, tc.clip_y1, {0}, {0} };
    memcpy(p->pat, tc.pat, 8);
    memcpy(p->skip, tc.skip, 8);
    tc_surface_begin(hint_rows, NULL, w, h, (w + 7) / 8);
    memset(hint_rows, 0, (size_t)((w + 7) / 8 * h));
    tc.font = 0;
    tc.text_step = tc.icons = 0;
    tc.opaque = 0;
    memset(tc.pat, 0xFF, 8);
    memset(tc.skip, 0, 8);
    tc_modes(16, TC_DRAW_INK);
}

static void pen_end(const pen_t *p) {
    tc_surface_end();
    tc.color = p->color; tc.cam_x = p->cx; tc.cam_y = p->cy; tc.font = p->font; tc.text_step = p->step; tc.icons = p->icons; tc.opaque = p->opaque;
    tc.clip_x0 = p->c0; tc.clip_y0 = p->c1; tc.clip_x1 = p->c2; tc.clip_y1 = p->c3;
    memcpy(tc.pat, p->pat, 8);
    memcpy(tc.skip, p->skip, 8);
    tc_modes(p->dither, p->mode);
}

static void rows_to_phys(uint8_t *phys, uint8_t flip, int x0, int y0, int w, int h) {
    const int ps = tc_phys_stride(), ss = (w + 7) / 8;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int px = x0 + x;
            uint8_t *d = &phys[(y0 + y) * ps + (px >> 3)], bit = (uint8_t)(0x80 >> (px & 7));
            int ink = (hint_rows[y * ss + (x >> 3)] >> (7 - (x & 7))) & 1;
            *d = (ink ^ (flip & 1)) ? (uint8_t)(*d | bit) : (uint8_t)(*d & ~bit);
        }
}

static void hints_paint(uint8_t *phys, uint8_t flip) {
    if (!tc_hints_zone()) return;
    int solid = 1;
    for (int i = 0; i < 8; i++) solid &= tc.border[i] == 0xFF;
    if (solid) flip = (uint8_t)~flip;
    const int k = tc_scale(), pw = tc_phys_w(), ps = tc_phys_stride(), lw = pw / k, batt = battery_level();
    const int reach = lw - (batt >= 0 ? BATT_ICON_W + 2 : 0);
    pen_t pen;
    pen_begin(&pen, lw, HINT_H);
    int x = 0;
    const int labels = tc_hints_visible();
    for (int i = 0; labels && i < HK_COUNT; i++) {
        const char *l = hint_cur.label[i];
        if (!l[0]) continue;
        int iw = hint_icon_w(i), w = iw + 2 + tc_text_width(l);
        if (x + w + 2 > reach) break;
        tc_color(1);
        if (hint_key_icon[i]) icon_draw(hint_key_icon[i], x + 1, 1);
        else tc_text(i == HK_START ? "START" : "SELECT", x + 1, 1);
        tc_text(l, x + 1 + iw + 2, 1);
        x += w + 2 + HINT_GAP;
    }
    int blink = tc_battery_low() && (frame_no / (uint32_t)(fps / 2)) & 1;
    if (batt >= 0) battery_icon(lw - BATT_ICON_W - 1, (HINT_H - BATT_ICON_H) / 2, batt, blink);
    pen_end(&pen);
    const int ls = (lw + 7) / 8;
    uint8_t *row = phys + (tc_phys_h() - HINT_H * k) * ps;
    for (int y = 0; y < HINT_H * k; y++, row += ps)
        for (int px = 0; px < ps * 8; px++) {
            int lx = px / k, ink = px < pw && lx < lw && ((hint_rows[(y / k) * ls + (lx >> 3)] >> (7 - (lx & 7))) & 1);
            uint8_t bit = (uint8_t)(0x80 >> (px & 7));
            row[px >> 3] = (ink ^ (flip & 1)) ? (uint8_t)(row[px >> 3] | bit) : (uint8_t)(row[px >> 3] & ~bit);
        }
}

static void battery_toast_paint(uint8_t *phys, uint8_t flip) {
    if (tc_hints_zone() || !battery_toast_on()) return;
    const int big = tc_phys_w() >= 320, old = tc.font;
    const char *t = tr(S_LOW_BATTERY, big);
    tc.font = 0;
    const int w = BATT_ICON_W + 9 + tc_text_width(t);
    tc.font = old;
    pen_t pen;
    pen_begin(&pen, w, HINT_H);
    tc_color(1);
    tc_rect(0, 0, w, HINT_H);
    battery_icon(3, (HINT_H - BATT_ICON_H) / 2, battery_level(), 0);
    tc_text(t, BATT_ICON_W + 6, 1);
    pen_end(&pen);
    rows_to_phys(phys, flip, tc_phys_w() - w, 0, w, HINT_H);
}

enum { MENU_HINT_S = 3 };
__attribute__((weak)) int tc_host_menu_hint(void) { return 0; }       /* Host hook: returns 1 when a person plays on this host. 0 suppresses the menu notice. */
static TC_STATE int menu_hint_seen, menu_hint_on;

static void menu_hint_run_start(void) {
    menu_hint_on = !menu_hint_seen && place != TC_PLACE_SHELL && tc_host_menu_hint();
    if (menu_hint_on) menu_hint_seen = 1;
}

static void menu_hint_paint(uint8_t *phys, uint8_t flip) {
    if (!menu_hint_on || frame_no >= (uint32_t)(MENU_HINT_S * fps)) return;
    const int big = tc_phys_w() >= 320, old = tc.font;
    char text[40];
    const char *lead = tc_board_now()->has_menu_button || tc_host_menu_key() ? "\xe2\x89\xa1 " : "START+SELECT ", *name = tr(S_MENU, big);
    int n = 0;
    for (; *lead; lead++) text[n++] = *lead;
    int room = (int)sizeof text - 1 - n, len = (int)slen(name);
    if (len > room) len = tc_utf8_cut(name, room);
    memcpy(text + n, name, (size_t)len);
    n += len;
    text[n] = 0;
    tc.font = 0;
    const int w = tc_text_width(text) + 6;
    tc.font = old;
    pen_t pen;
    pen_begin(&pen, w, HINT_H);
    tc_color(1);
    tc_rect(0, 0, w, HINT_H);
    tc_text(text, 3, 1);
    pen_end(&pen);
    rows_to_phys(phys, flip, (tc_phys_w() - w) / 2, 0, w, HINT_H);
}

static void notice_paint(uint8_t *phys, uint8_t flip) {
    if (frame_no >= notice_until) return;
    const int big = tc_phys_w() >= 320, old = tc.font, save = notice == NOTICE_SAVE_REFUSED;
    const int lines[2] = { save ? S_SAVE_REFUSED : S_OFF_REFUSED, S_SAVE_SPACE };
    for (int i = 0; i <= save; i++) {
        const char *text = tr(lines[i], big);
        tc.font = 0;
        const int w = tc_text_width(text) + 6;
        tc.font = old;
        pen_t pen;
        pen_begin(&pen, w, HINT_H);
        tc_color(1);
        tc_rect(0, 0, w, HINT_H);
        tc_text(text, 3, 1);
        pen_end(&pen);
        rows_to_phys(phys, flip, (tc_phys_w() - w) / 2, i * HINT_H, w, HINT_H);
    }
}

static void chord_paint(uint8_t *phys, uint8_t flip);

static void chrome_paint(uint8_t *phys, uint8_t flip) {
    hints_paint(phys, flip);
    battery_toast_paint(phys, flip);
    menu_hint_paint(phys, flip);
    notice_paint(phys, flip);
    chord_paint(phys, flip);
}

__attribute__((weak)) const char *tc_program_id(void) { return ""; }
__attribute__((weak)) int tc_host_setting_load(const char *key, int max) { (void)key; (void)max; return -1; }
__attribute__((weak)) void tc_host_setting_store(const char *key, int v) { (void)key; (void)v; }

static TC_STATE int music_vol = 10, sfx_vol = 10, levels_loaded;
static int diff_n, diff_sel;

static int clamp10(int v) { return v < 0 ? 0 : v > 10 ? 10 : v; }

int tc_music_volume(void) { return music_vol; }
int tc_sfx_volume(void) { return sfx_vol; }

void tc_set_music_volume(int v) {
    music_vol = clamp10(v);
    levels_loaded = 1;
    tc_audio_set_class_gain(music_vol, sfx_vol);
    tc_host_setting_store("music", music_vol);
}

void tc_set_sfx_volume(int v) {
    sfx_vol = clamp10(v);
    levels_loaded = 1;
    tc_audio_set_class_gain(music_vol, sfx_vol);
    tc_host_setting_store("sfx", sfx_vol);
}

int tc_lang(void) { return lang; }
const char *tc_back_text(void) { return tr(S_BACK, tc_phys_w() >= 320); }

void tc_set_lang(int v) {
    lang = v >= 0 && v < TC_LANGS ? v : TC_LANG_EN;
    levels_loaded = 1;
    tc_host_setting_store("lang", lang);
}

const char *tc_lang_code(int v) { return v >= 0 && v < TC_LANGS ? langs[v].code : ""; }
int tc_lang_code_copy(uint8_t *o, int o_len) {
    const char *c = tc_lang_code(tc_lang());
    int n = 0;
    if (o_len < TC_LANG_CODE_MAX) return -1;
    while ((o[n] = (uint8_t)c[n]) != 0) n++;
    return n;
}
const char *tc_lang_name(int v) { return v >= 0 && v < TC_LANGS ? langs[v].name : ""; }

/* Chinese matches only Simplified Chinese, because Traditional Chinese is not offered. */
int tc_lang_find(const char *tag) {
    int n = 0;
    while (tag[n] && tag[n] != '-' && tag[n] != '_') n++;
    for (int i = 0; i < TC_LANGS; i++) {
        const char *c = langs[i].code;
        int k = 0;
        while (c[k] && c[k] != '-') k++;
        if (k != n) continue;
        int same = 1;
        for (int j = 0; j < n; j++) same &= (tag[j] | 0x20) == c[j];
        if (!same) continue;
        if (i != TC_LANG_ZH || !tag[n]) return i;
        const char *r = tag + n + 1;
        int hant = (r[0] | 0x20) == 'h' && (r[1] | 0x20) == 'a' && (r[2] | 0x20) == 'n' && (r[3] | 0x20) == 't';
        int tw = ((r[0] | 0x20) == 't' && (r[1] | 0x20) == 'w') || ((r[0] | 0x20) == 'h' && (r[1] | 0x20) == 'k') || ((r[0] | 0x20) == 'm' && (r[1] | 0x20) == 'o');
        return hant || tw ? -1 : i;
    }
    return -1;
}

/* ---- difficulty: the declared names (help text field `diff`, "easy normal hard"), the choice stored under "diff:<program id>" ---- */
static char setting_key_buf[16 + 64];

const char *tc_setting_key(const char *prefix) {   /* Returns NULL without a program id. The prefix is at most 15 bytes. */
    const char *id = tc_program_id();
    if (!id[0]) return NULL;
    int p = 0, n = 0;
    for (; prefix[p]; p++) setting_key_buf[p] = prefix[p];
    for (; id[n] && n < 63; n++) setting_key_buf[p + n] = id[n];
    setting_key_buf[p + n] = 0;
    return setting_key_buf;
}
static const char *diff_key(void) { return tc_setting_key("diff:"); }

static uint32_t diff_reads, watch_reads, watch_from;
static int diff_touched, diff_watch, diff_next;

int tc_difficulty(void) { diff_called = 1; diff_reads++; return diff_sel; }
int tc_difficulty_next_game(void) { return diff_next; }

static void diff_menu_closed(void) {
    if (!diff_touched) return;
    diff_touched = 0;
    diff_watch = 1;
    watch_reads = diff_reads;
    watch_from = frame_no;
}

static void diff_after_updates(void) {
    if (!diff_watch) return;
    if (diff_reads != watch_reads) { diff_watch = 0; return; }
    if (frame_no - watch_from < (uint32_t)fps) return;
    diff_watch = 0;
    diff_next = 1;
    const char *key = tc_setting_key("diffnext:");
    if (key) tc_host_setting_store(key, 1);
}
int tc_difficulty_used(void) { return diff_called; }
int tc_difficulty_count(void) { return diff_n; }

void tc_set_difficulty(int i) {
    if (!diff_n) return;
    diff_sel = i < 0 ? 0 : i >= diff_n ? diff_n - 1 : i;
    const char *key = diff_key();
    if (key) tc_host_setting_store(key, diff_sel);
}

static int diff_name(int i, char *out) {        /* out must hold TC_DIFF_NAME_MAX + 1 bytes. */
    const char *t = tc_help_running()->diff;
    while (i-- > 0) { while (*t && *t != ' ') t++; if (*t) t++; }
    int n = 0;
    while (t[n] && t[n] != ' ') { out[n] = t[n]; n++; }
    out[n] = 0;
    return n;
}

static void settings_run_start(void) {
    if (!levels_loaded) {
        levels_loaded = 1;
        int m = tc_host_setting_load("music", 10), s = tc_host_setting_load("sfx", 10);
        if (m >= 0 && m <= 10) music_vol = m;
        if (s >= 0 && s <= 10) sfx_vol = s;
        int l = tc_host_setting_load("lang", TC_LANGS - 1);
        if (l >= 0 && l < TC_LANGS) lang = l;
        color_load();
        int hn = tc_host_setting_load("hints", 1);
        if (hn == 0 || hn == 1) hints_on = hn;
        tc_audio_set_class_gain(music_vol, sfx_vol);
    }
    const char *t = tc_help_running()->diff;
    diff_n = t[0] != 0;
    for (; *t; t++) diff_n += *t == ' ';
    diff_sel = diff_n ? (diff_n - 1) / 2 : 0;
    const char *key = diff_n ? diff_key() : NULL;
    int v = key ? tc_host_setting_load(key, diff_n - 1) : -1;
    if (v >= 0 && v < diff_n) diff_sel = v;
    diff_touched = diff_watch = 0;
    key = diff_n ? tc_setting_key("diffnext:") : NULL;
    diff_next = key && tc_host_setting_load(key, 1) == 1;
}

static int diff_row(void) { return diff_n && diff_called; }
static int main_page(int *ids) {
    static const uint8_t GAME[] = { ITEM_CONTINUE, ITEM_RESTART, ITEM_SHELL, ITEM_SETTINGS, ITEM_HELP, ITEM_ABOUT };
    static const uint8_t SHELL[] = { ITEM_SETTINGS, ITEM_HELP };
    static const uint8_t NO_GAME[] = { ITEM_SHELL, ITEM_SETTINGS, ITEM_ABOUT };
    const int where = tc_run_error() ? TC_PLACE_NO_GAME : place;
    const uint8_t *src = where == TC_PLACE_SHELL ? SHELL : where == TC_PLACE_NO_GAME ? NO_GAME : GAME;
    const int n = where == TC_PLACE_SHELL ? (int)sizeof SHELL : where == TC_PLACE_NO_GAME ? (int)sizeof NO_GAME : (int)sizeof GAME;
    int k = 0;
    for (; k < n; k++) ids[k] = src[k];
    if (tc_host_can_hibernate()) ids[k++] = ITEM_OFF;
    return k;
}
static int settings_row_shown(int id) { return id == ITEM_DIFFICULTY ? diff_row() : id == ITEM_PICTURE ? tc_pic_used() : id == ITEM_BACKLIGHT ? bl_steps() > 0 :
#ifdef TC_TRUE_TONES
    id == ITEM_TONES ? tc_tones_offered() :
#endif
    id != ITEM_COLORS || tc_colors_available(); }
static int settings_rows(void) { int n = 0; for (int id = ITEM_DIFFICULTY; id < ITEMS; id++) n += settings_row_shown(id); return n; }
static int sys_items(void) { int ids[ITEMS]; return menu_page == PAGE_MAIN ? main_page(ids) : settings_rows(); }
static int item_id(int i) {
    if (menu_page != PAGE_MAIN) {
        for (int id = ITEM_DIFFICULTY; id < ITEMS; id++) if (settings_row_shown(id) && i-- == 0) return id;
        return ITEMS - 1;
    }
    int ids[ITEMS];
    main_page(ids);
    return ids[i];
}

static int row_step(int v, uint32_t b) { return v + ((b & TC_BTN_RIGHT) ? 1 : 0) - ((b & TC_BTN_LEFT) ? 1 : 0); }

static int settings_menu_step(int id, uint32_t b) {
    if (id == ITEM_VOLUME && (b & (TC_BTN_LEFT | TC_BTN_RIGHT))) tc_set_volume(row_step(volume, b));
    else if (id == ITEM_MUSIC && (b & (TC_BTN_LEFT | TC_BTN_RIGHT))) tc_set_music_volume(row_step(music_vol, b));
    else if (id == ITEM_SFX && (b & (TC_BTN_LEFT | TC_BTN_RIGHT))) tc_set_sfx_volume(row_step(sfx_vol, b));
    else if (id == ITEM_BACKLIGHT && (b & (TC_BTN_LEFT | TC_BTN_RIGHT))) tc_set_backlight(row_step(tc_backlight(), b));
    else if (id == ITEM_LANGUAGE && (b & (TC_BTN_LEFT | TC_BTN_RIGHT | TC_BTN_A | TC_BTN_START))) tc_set_lang((lang + ((b & TC_BTN_LEFT) ? TC_LANGS - 1 : 1)) % TC_LANGS);
    else if (id == ITEM_HINTS && (b & (TC_BTN_LEFT | TC_BTN_RIGHT | TC_BTN_A | TC_BTN_START))) tc_set_hints_enabled(!hints_on);
    else if (id == ITEM_COLORS && (b & (TC_BTN_LEFT | TC_BTN_RIGHT | TC_BTN_A | TC_BTN_START))) tc_set_colors((color_sel + ((b & TC_BTN_LEFT) ? tc_color_count() - 1 : 1)) % tc_color_count());
    else if (id == ITEM_PICTURE && (b & (TC_BTN_LEFT | TC_BTN_RIGHT | TC_BTN_A | TC_BTN_START))) tc_pic_mode_step(b & TC_BTN_LEFT ? -1 : 1);
#ifdef TC_TRUE_TONES
    else if (id == ITEM_TONES && (b & (TC_BTN_LEFT | TC_BTN_RIGHT | TC_BTN_A | TC_BTN_START))) tc_tones_set(!tc_tones());
#endif
    else if (id == ITEM_DIFFICULTY && (b & (TC_BTN_LEFT | TC_BTN_RIGHT | TC_BTN_A | TC_BTN_START)))
        { tc_set_difficulty((diff_sel + ((b & TC_BTN_LEFT) ? diff_n - 1 : 1)) % diff_n); diff_touched = 1; }
    else return 0;
    return 1;
}

const char *tc_pic_mode_name(int mode, int big) {
    static const uint8_t TEXT[TC_PIC_MODES] = { S_PIC_THRESHOLD, S_PIC_TONES, S_PIC_BAYER, S_PIC_CONTRAST, S_PIC_ATKINSON };
    return mode >= 0 && mode < TC_PIC_MODES ? tr(TEXT[mode], big) : "";
}

/* buf must hold at least 8 bytes and at least TC_DIFF_NAME_MAX + 1 bytes. */
static const char *settings_value(int id, char *buf) {
    int v;
    if (id == ITEM_DIFFICULTY) { diff_name(diff_sel, buf); return buf; }
    if (id == ITEM_LANGUAGE) return langs[lang].name;
    if (id == ITEM_PICTURE) return tc_pic_mode_name(tc_pic_mode(), tc_phys_w() >= 320);
    if (id == ITEM_VOLUME) v = volume;
    else if (id == ITEM_MUSIC) v = music_vol;
    else if (id == ITEM_SFX) v = sfx_vol;
    else if (id == ITEM_BACKLIGHT) v = tc_backlight() + 1;
    else return NULL;
    int k = 0;
    buf[k++] = '<';
    buf[k++] = ' ';
    if (v == 10) buf[k++] = '1';
    buf[k++] = (char)('0' + v % 10);
    buf[k++] = ' ';
    buf[k++] = '>';
    buf[k] = 0;
    return buf;
}
