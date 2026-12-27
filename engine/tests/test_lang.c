#include "test.h"
#include "tc_state.h"
#include "store.h"
#define TC_LANG_SOURCE
#include "lang.inc"
#include "lang_shell.inc"
#include "lang_launch.inc"

enum { CELL = 6 };

static int width0(const char *s) { tc_font(0); return tc_text_width(s); }

static int valid_utf8(const char *s) {
    const uint8_t *p = (const uint8_t *)s;
    while (*p) {
        int n = *p < 0x80 ? 1 : (*p & 0xE0) == 0xC0 ? 2 : (*p & 0xF0) == 0xE0 ? 3 : (*p & 0xF8) == 0xF0 ? 4 : 0;
        if (!n) return 0;
        for (int i = 1; i < n; i++) if ((p[i] & 0xC0) != 0x80) return 0;
        p += n;
    }
    return 1;
}

static int has_glyph(uint32_t cp, int f) {
    tc_font(f);
    if (cp == ' ' || cp == 0xA0 || cp == 0x3000 || cp == '\n') return 1;
    if (tc_cells(cp) == 1) return cp == '?' || memcmp(tc_glyph(cp), tc_glyph('?'), (size_t)tc_font_h()) != 0;
    char s[5] = {(char)(0xE0 | (cp >> 12)), (char)(0x80 | ((cp >> 6) & 0x3F)), (char)(0x80 | (cp & 0x3F)), 0};
    tc_cls(0); tc_color(1);
    tc_text(s, 0, 0);
    return count_ink() > 0;
}

static int drawable(const char *s, int l, const char *what) {
    int ok = 1;
    for (int f = 0; f < TC_FONTS; f++) {
        const char *p = s;
        uint32_t cp;
        while ((cp = tc_utf8_next(&p)) != 0)
            if (!has_glyph(cp, f)) { printf("%s (language %d): U+%04X has no glyph in font %d: %s\n", what, l, cp, f, s); ok = 0; }
    }
    return ok;
}

static void test_complete_and_drawable(void) {
    CHECK_EQ(TC_LANGS, 9);
    for (int l = 0; l < TC_LANGS; l++) {
        CHECK(langs[l].code[0] && langs[l].name[0] && valid_utf8(langs[l].name));
        CHECK(drawable(langs[l].name, l, "name"));
        for (int id = 0; id < STR_COUNT; id++)
            for (int c = 0; c < 2; c++) {
                const char *s = str_tab[l][id][c];
                CHECK(s != NULL);
                if (!s) continue;
                CHECK(valid_utf8(s) && (s[0] || id == S_COLON));
                CHECK(drawable(s, l, "text"));
            }
        for (int r = 0; r < REASONS; r++) {
            CHECK(valid_utf8(reasons[l][r]));
            CHECK(drawable(reasons[l][r], l, "reason"));
            if (l) for (const char *a = reasons[0][r], *b = reasons[l][r]; ; ) {
                const char *pa = strchr(a, '%'), *pb = strchr(b, '%');
                CHECK((pa != NULL) == (pb != NULL));
                if (!pa || !pb) break;
                CHECK_EQ(pa[1], pb[1]);
                a = pa + 1;
                b = pb + 1;
            }
            char out[TC_WHY_BYTES];
            snprintf(out, sizeof out, reasons[l][r], 400u, 240u, 128u, 64u);
            CHECK(strlen(out) < TC_WHY_BYTES - 1 && valid_utf8(out));
        }
        const shell_row *rows = shell_langs[l].rows;
        for (unsigned i = 0; l != TC_LANG_RU && i < shell_langs[l].n; i++) {
            CHECK(valid_utf8(rows[i].tr));
            CHECK(drawable(rows[i].tr, l, "launcher text"));
        }
    }
    for (unsigned i = 0; i < shell_langs[TC_LANG_EN].n; i++) CHECK(drawable(shell_texts[i].ru, TC_LANG_RU, "launcher key"));
}

static void test_pack_equals_source(void) {
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < TC_LANGS; k++) {
            const int l = pass ? TC_LANGS - 1 - k : k;
            for (int id = 0; id < STR_COUNT; id++)
                for (int b = 0; b < 2; b++) {
                    const char *src = str_tab[l][id][b] ? str_tab[l][id][b] : str_tab[TC_LANG_EN][id][b];
                    CHECK(!strcmp(tc_lang_menu(l, id, b), src));
                    if (strcmp(tc_lang_menu(l, id, b), src)) printf("  language %d, id %d/%d: '%s' is not '%s'\n", l, id, b, tc_lang_menu(l, id, b), src);
                }
            for (unsigned i = 0; i < shell_langs[TC_LANG_EN].n; i++) {
                const char *ru = shell_texts[i].ru, *want = l == TC_LANG_RU ? "" : shell_texts[i].tr;
                for (unsigned j = 0; l != TC_LANG_RU && j < shell_langs[l].n; j++) if (!strcmp(shell_langs[l].rows[j].ru, ru)) want = shell_langs[l].rows[j].tr;
                CHECK_EQ(tc_lang_shell_row(ru), (int)i);
                CHECK(!strcmp(tc_lang_shell(l, (int)i), want));
            }
            for (int r = 0; r < REASONS; r++) CHECK(!strcmp(tc_lang_reason(l, r), reasons[l][r]));
        }
    CHECK_EQ(tc_lang_shell_row("not a key of the launcher"), -1);
    /* Contract of lang_pack.h: a returned text stays valid after requests for three texts from three other blocks. */
    const char *first = tc_lang_shell(TC_LANG_UK, 0);
    char copy[256];
    snprintf(copy, sizeof copy, "%s", first);
    tc_lang_menu(TC_LANG_UK, 0, 0); tc_lang_reason(TC_LANG_UK, 0); tc_lang_shell(TC_LANG_UK, (int)shell_langs[TC_LANG_EN].n - 1);
    CHECK(!strcmp(first, copy));
}

static int cells_wide(const char *s) { return width0(s) / CELL; }

typedef struct { int w, h, big, avail; } screen_t;
static const screen_t SCREENS[] = { { 400, 240, 1, 340 - 2 * 14 }, { 384, 168, 0, 368 - 2 * 3 - 6 }, { 128, 64, 0, 112 - 2 * 3 - 6 } };

static void check_row(int l, int id, int full_value, int short_value, const screen_t *sc) {
    const int s = sc->big ? 2 : 1, label = width0(tr(id, 1)) * s;
    int need = label + (full_value ? (full_value + 1) * CELL * s : 0);
    if (need > sc->avail) need = sc->big ? label + (full_value + 1) * CELL : width0(tr(id, 0)) + (short_value ? (short_value + 1) * CELL : 0);
    if (need > sc->avail) printf("language %d, %dx%d: the row %d needs %d px of %d\n", l, sc->w, sc->h, id, need, sc->avail);
    CHECK(need <= sc->avail);
}
static int longer(int a, int b, int full) { return cells_wide(tr(a, full)) > cells_wide(tr(b, full)) ? cells_wide(tr(a, full)) : cells_wide(tr(b, full)); }

static void test_menu_rows(void) {
    for (int l = 0; l < TC_LANGS; l++) {
        lang = l;
        for (unsigned k = 0; k < sizeof SCREENS / sizeof *SCREENS; k++) {
            const screen_t *sc = &SCREENS[k];
            const int on = longer(S_ON, S_OFF, 1), on0 = longer(S_ON, S_OFF, 0), as = cells_wide(tr(S_CHIP_ENFORCE, 1)), as0 = cells_wide(tr(S_CHIP_ENFORCE, 0));
            const int level = 6, name = cells_wide(langs[l].name);
            check_row(l, S_VOLUME, level, level, sc); check_row(l, S_MUSIC, level, level, sc); check_row(l, S_SFX, level, level, sc); check_row(l, S_BACKLIGHT, 5, 5, sc);
            check_row(l, S_INVERT, on, on0, sc); check_row(l, S_HINTS, on, on0, sc);
            check_row(l, S_CHIP, as > on ? as : on, as0 > on0 ? as0 : on0, sc);
            check_row(l, S_LANGUAGE, name, name, sc);
            check_row(l, S_DIFFICULTY, 8, 8, sc);
            for (int id = S_CONTINUE; id <= S_ABOUT; id++) check_row(l, id, id == S_SETTINGS, id == S_SETTINGS, sc);
            check_row(l, S_TURN_OFF, 0, 0, sc);
            CHECK(width0(tr(S_RECEIVE, sc->w >= 320)) + 12 <= sc->w);
        }
    }
}

static void test_screens(void) {
    for (int l = 0; l < TC_LANGS; l++) {
        lang = l;
        for (unsigned k = 0; k < sizeof SCREENS / sizeof *SCREENS; k++) {
            const screen_t *sc = &SCREENS[k];
            tc_font(sc->h >= 120 ? 1 : 0);
            const int cw = tc_font_w(), margin = sc->w >= 160 ? 6 : 2, room = sc->w - 2 * margin;
            CHECK(tc_text_width(tr(S_HOWTO, 1)) <= room - 2 * cw);
            CHECK(tc_text_width(tr(S_ABOUT_CONSOLE, sc->w >= 200)) <= room - 4 * cw);
            CHECK(tc_text_width(tr(S_ABOUT_GAME, 1)) <= room - 4 * cw);
            const int cols = room / cw;
            for (int id = S_MADE_WITH; id <= S_FREE; id++) {
                char row[64];
                snprintf(row, sizeof row, "%s%s", tr(id, sc->w >= 200), tr(S_COLON, 1));
                if (tc_text_width(row) / cw > cols - 4) printf("language %d, %dx%d: the About label %s is %d of %d cells\n", l, sc->w, sc->h, row, tc_text_width(row) / cw, cols);
                CHECK(tc_text_width(row) / cw <= cols - 4);
            }
            if (!sc->big) CHECK(width0(tr(S_LOW_BATTERY, 0)) + 17 + 9 <= sc->w);
            CHECK(width0(tr(S_SAVE_REFUSED, sc->w >= 320)) + 6 <= sc->w);
            CHECK(width0(tr(S_SAVE_SPACE, sc->w >= 320)) + 6 <= sc->w);
            CHECK(width0(tr(S_OFF_REFUSED, sc->w >= 320)) + 6 <= sc->w);
            CHECK(width0(tr(S_CH_NO_PICTURE, sc->w >= 320)) + 6 <= sc->w);
            CHECK(width0(tr(S_VOLUME, sc->w >= 320)) + 6 + 43 <= sc->w);
            CHECK(width0(tr(S_CH_SOUND, sc->w >= 320)) + width0(tr(S_COLON, 1)) + width0(tr(S_OFF, sc->w >= 320)) + 6 <= sc->w);
            CHECK(width0(tr(S_CH_PICTURE, sc->w >= 320)) + width0(tr(S_COLON, 1))+ width0("Threshold") + 6 <= sc->w);
        }
    }
    tc_font(0);
}

static void test_launcher_widths(void) {
    static const char *const TITLES[] = { "Принять звуком", "Установить?", "Память", "Быстрые клавиши", "Добавить игру", "Недавние", "Свои файлы", "Игры" };
    static const char *const NAMES[] = { "О приставке", "Выбрать файл", "Принять по Wi-Fi" };
    static const char *const KEYS[] = { "открыть", "играть", "справка", "полка", "вся полка", "назад", "об игре", "листать", "дальше", "откатить", "отмена",
        "удалить", "версия", "откат", "страница", "установить", "нет" };
    static const char *const ASKS[] = { "A ещё раз: откатить", "A ещё раз: удалить", "A  да      B  нет" };
    for (int l = 0; l < TC_LANGS; l++) {
        tc_set_lang(l);
        for (unsigned i = 0; i < sizeof TITLES / sizeof *TITLES; i++) {
            if (cells_wide(tc_sys_tr(TITLES[i])) > 17) printf("language %d: the title %s is %d cells\n", l, tc_sys_tr(TITLES[i]), cells_wide(tc_sys_tr(TITLES[i])));
            CHECK(cells_wide(tc_sys_tr(TITLES[i])) <= 17);
        }
        for (unsigned i = 0; i < sizeof NAMES / sizeof *NAMES; i++) CHECK(cells_wide(tc_sys_tr(NAMES[i])) <= 20);
        for (unsigned i = 0; i < sizeof KEYS / sizeof *KEYS; i++) {
            if (cells_wide(tc_sys_tr(KEYS[i])) > 12) printf("language %d: the key label %s is %d cells\n", l, tc_sys_tr(KEYS[i]), cells_wide(tc_sys_tr(KEYS[i])));
            CHECK(cells_wide(tc_sys_tr(KEYS[i])) <= 12);
        }
        for (unsigned i = 0; i < sizeof ASKS / sizeof *ASKS; i++) {
            if (cells_wide(tc_sys_tr(ASKS[i])) > 21) printf("language %d: the question %s is %d cells\n", l, tc_sys_tr(ASKS[i]), cells_wide(tc_sys_tr(ASKS[i])));
            CHECK(cells_wide(tc_sys_tr(ASKS[i])) <= 21);
        }
    }
    tc_set_lang(0);
}

static void test_list(void) {
    static const char *const CODES[TC_LANGS] = {"en", "ru", "uk", "zh-Hans", "es", "pt", "de", "fr", "ja"};
    for (int l = 0; l < TC_LANGS; l++) {
        CHECK(!strcmp(tc_lang_code(l), CODES[l]));
        CHECK(!strcmp(tc_lang_name(l), langs[l].name));
        CHECK_EQ(tc_lang_find(CODES[l]), l);
    }
    CHECK(!strcmp(tc_lang_code(-1), "") && !strcmp(tc_lang_code(TC_LANGS), ""));
    CHECK_EQ(tc_lang_find("uk-UA"), TC_LANG_UK);
    CHECK_EQ(tc_lang_find("pt_BR"), TC_LANG_PT);
    CHECK_EQ(tc_lang_find("PT-pt"), TC_LANG_PT);
    CHECK_EQ(tc_lang_find("zh"), TC_LANG_ZH);
    CHECK_EQ(tc_lang_find("zh-CN"), TC_LANG_ZH);
    CHECK_EQ(tc_lang_find("zh-Hans-CN"), TC_LANG_ZH);
    CHECK_EQ(tc_lang_find("zh-TW"), -1);
    CHECK_EQ(tc_lang_find("zh-Hant"), -1);
    CHECK_EQ(tc_lang_find("zh-HK"), -1);
    CHECK_EQ(tc_lang_find("ja-JP"), TC_LANG_JA);
    CHECK_EQ(tc_lang_find("ko"), -1);
    CHECK_EQ(tc_lang_find("e"), -1);
    CHECK_EQ(tc_lang_find(""), -1);
    tc_set_lang(TC_LANGS + 3);
    CHECK_EQ(tc_lang(), TC_LANG_EN);
    for (int l = 0; l < TC_LANGS; l++) { tc_set_lang(l); CHECK_EQ(tc_lang(), l); }
    tc_set_lang(0);
}

void test_lang(void) {
    tc_set_scale(1);
    test_list();
    test_complete_and_drawable();
    test_pack_equals_source();
    test_menu_rows();
    test_screens();
    test_launcher_widths();
}
