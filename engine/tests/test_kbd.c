#include "test.h"
#include "tc_state.h"
#include "boards.h"
#include "lang.inc"

int tc_kbd_probe(int what);

static int updates, draws, ask;
static const char *ask_prompt = "Name", *ask_def = "";
static int ask_max = 16, ask_flags, ask_result = 99;
static uint32_t now;

static void p_update(void) {
    updates++;
    if (ask) { ask = 0; ask_result = tc_kbd_open(ask_prompt, ask_def, ask_max, ask_flags); }
}
static void p_draw(void) { draws++; tc_cls(0); tc_color(1); tc_rectfill(0, 0, 5, 5); }
static const tc_program prog = { NULL, p_update, p_draw };

static int step(uint32_t ms) { now += ms; return tc_advance(now); }
static void press(uint32_t b) { tc_set_buttons(b); step(17); tc_set_buttons(0); step(17); }
static int ink(int x, int y) { return (tc_screen()[y * tc_phys_stride() + (x >> 3)] >> (7 - (x & 7))) & 1; }

static void open_kbd(const char *prompt, const char *def, int maxlen, int flags) {
    ask_prompt = prompt; ask_def = def; ask_max = maxlen; ask_flags = flags;
    ask = 1;
    step(17);
}
static void start(int board) {
    tb_use(board);
    tc_set_lang(TC_LANG_EN);
    lang = TC_LANG_EN;
    updates = draws = ask = 0;
    tc_set_buttons(0);
    tc_input_latch();
    tc_run(&prog);
    now = 1000;
    tc_advance(now);
    step(17);
}
static int read_text(char *out, int cap) { return tc_kbd(out, cap); }
static void finish(char *out, int cap, int *n) { press(TC_BTN_START); *n = read_text(out, cap); }

static void test_open_and_freeze(void) {
    start(TB_LS027B7DH01);
    CHECK_EQ(tc_kbd_active(), 0);
    CHECK_EQ(tc_kbd(NULL, 0), -1);
    open_kbd("Name", "", 8, 0);
    CHECK_EQ(ask_result, 0);
    CHECK_EQ(tc_kbd_active(), 1);
    CHECK_EQ(tc_kbd_open("again", "", 8, 0), -1);
    CHECK_EQ(tc_kbd(NULL, 0), -1);
    const int u = updates, d = draws;
    CHECK(ink(2, 2));
    for (int i = 0; i < 10; i++) step(17);
    CHECK_EQ(updates, u); CHECK_EQ(draws, d);
    long panel = 0;
    for (int y = 40; y < 200; y++) for (int x = 40; x < 360; x++) panel += ink(x, y);
    CHECK(panel > 500);
    char t[8];
    int n;
    finish(t, sizeof t, &n);
    CHECK_EQ(n, 0);
    CHECK_EQ(tc_kbd_active(), 0);
    for (int i = 0; i < 3; i++) step(17);
    CHECK(updates > u);
    CHECK(ink(2, 2));
    CHECK_EQ(tc_kbd(NULL, 0), -1);
}

static void test_type_delete_case_page(void) {
    start(TB_LS027B7DH01);
    open_kbd("Name", "", 8, 0);
    char t[40];
    int n;
    press(TC_BTN_A);
    press(TC_BTN_RIGHT); press(TC_BTN_A);
    press(TC_BTN_X);
    press(TC_BTN_Y); press(TC_BTN_A);
    finish(t, sizeof t, &n);
    CHECK_EQ(n, 4); CHECK(!strcmp(t, "ab B"));
    open_kbd("Name", "ab", 8, 0);
    press(TC_BTN_B);
    press(TC_BTN_B);
    press(TC_BTN_B);
    press(TC_BTN_SELECT); press(TC_BTN_A);
    finish(t, sizeof t, &n);
    CHECK(!strcmp(t, "0"));
    open_kbd("Name", "", 8, TC_KBD_UPPER);
    press(TC_BTN_A);
    press(TC_BTN_DOWN); press(TC_BTN_A);
    finish(t, sizeof t, &n);
    CHECK(t[0] == 'A' && n == 2 && t[1] >= 'A' && t[1] <= 'Z');
    open_kbd("Name", "", 8, 0);
    press(TC_BTN_LEFT); press(TC_BTN_A);
    finish(t, sizeof t, &n);
    CHECK_EQ(n, 1);
    CHECK(t[0] != 'a');
}

static void test_cancel_and_second_asks(void) {
    start(TB_LS027B7DH01);
    open_kbd("Name", "x", 8, 0);
    press(TC_BTN_A);
    tc_set_buttons(TC_BTN_MENU); step(17);
    tc_set_buttons(0); step(17);
    CHECK_EQ(tc_kbd_active(), 0);
    CHECK_EQ(tc_kbd(NULL, 0), -2);
    CHECK_EQ(tc_kbd(NULL, 0), -1);
    open_kbd("Again", "keep", 8, 0);
    char t[16];
    int n;
    finish(t, sizeof t, &n);
    CHECK(n == 4 && !strcmp(t, "keep"));
    open_kbd("a", "", 8, 0);
    tc_kbd_key(TC_KEY_ESCAPE);
    step(17);
    CHECK_EQ(tc_kbd(NULL, 0), -2);
}

static void test_limits_and_flags(void) {
    start(TB_LS027B7DH01);
    char t[300];
    int n;
    open_kbd("N", "abcdef", 3, 0);
    for (int i = 0; i < 5; i++) press(TC_BTN_A);
    finish(t, sizeof t, &n);
    CHECK(n == 3 && !strcmp(t, "abc"));
    open_kbd("N", "", 1000, 0);
    for (int i = 0; i < TC_KBD_CHARS + 5; i++) press(TC_BTN_A);
    finish(t, sizeof t, &n);
    CHECK_EQ(n, 255);
    open_kbd("N", "", 0, 0);
    press(TC_BTN_A); press(TC_BTN_A);
    finish(t, sizeof t, &n);
    CHECK_EQ(n, 1);
    open_kbd("N", "12ab3", 8, TC_KBD_DIGITS);
    press(TC_BTN_A); press(TC_BTN_X); press(TC_BTN_Y); press(TC_BTN_SELECT); press(TC_BTN_A);
    tc_kbd_key('z'); tc_kbd_key('7'); step(17);
    finish(t, sizeof t, &n);
    CHECK(!strcmp(t, "123007"));
    open_kbd("N", "", 8, 0);
    press(TC_BTN_A); press(TC_BTN_A); press(TC_BTN_A);
    press(TC_BTN_START);
    CHECK_EQ(tc_kbd(t, 3), 2);
    CHECK(!strcmp(t, "aa"));
}

static void test_host_keys(void) {
    start(TB_LS027B7DH01);
    char t[40];
    int n;
    open_kbd("N", "", 10, 0);
    CHECK_EQ(tc_kbd_active(), 1);
    tc_kbd_key('h'); tc_kbd_key('i'); tc_kbd_key(' ');
    tc_kbd_key(0xE9);
    tc_kbd_key(0x1F600);
    tc_kbd_key(0x0A);
    tc_kbd_key(TC_KEY_BACKSPACE); tc_kbd_key('o');
    tc_kbd_key(TC_KEY_DOWN); tc_kbd_key(TC_KEY_RIGHT); tc_kbd_key(TC_KEY_TAB);
    tc_kbd_key(TC_KEY_ENTER);
    step(17);
    n = read_text(t, sizeof t);
    CHECK_EQ(n, 4); CHECK(!strcmp(t, "hi o"));
    open_kbd("N", "", 10, 0);
    tc_kbd_key(0xE9); tc_kbd_key('x');
    tc_kbd_key(TC_KEY_BACKSPACE); tc_kbd_key(TC_KEY_BACKSPACE);
    tc_kbd_key(0x4E2D);
    tc_kbd_key(TC_KEY_ENTER);
    step(17);
    n = read_text(t, sizeof t);
    CHECK_EQ(n, 3); CHECK(!memcmp(t, "\xE4\xB8\xAD", 3));
    tc_kbd_key('q');
    step(17);
    open_kbd("N", "", 10, 0);
    step(17);
    tc_kbd_key(TC_KEY_ENTER); step(17);
    CHECK_EQ(read_text(t, sizeof t), 0);
}

static void test_languages(void) {
    for (int b = 0; b < TB_COUNT; b++) {
        for (int l = 0; l < TC_LANGS; l++) {
            start(b);
            tc_set_lang(l);
            lang = l;
            open_kbd("Name", "", TC_KBD_CHARS, 0);
            const int w = tc_phys_w(), h = tc_phys_h(), pages = tc_kbd_probe(5);
            int lang_pages = 0;
            CHECK(pages >= 1);
            for (int p = 0; p < pages; p++) {
                const int cols = tc_kbd_probe(0), rows = tc_kbd_probe(1);
                int on_page = 0;
                CHECK(cols >= 1 && rows >= 1);
                CHECK(tc_kbd_probe(2) <= w); CHECK(tc_kbd_probe(3) <= h);
                CHECK(tc_kbd_probe(8) <= h);
                if (tc_kbd_probe(4)) {
                    CHECK(tc_kbd_probe(3) <= tc_kbd_probe(4));
                    CHECK(tc_kbd_probe(4) + 10 * tc_kbd_probe(10) <= tc_kbd_probe(8));
                }
                for (int k = 0; k < cols * rows; k++) {
                    if (tc_kbd_probe(12)) {
                        on_page = 1;
                        for (int i = 1; i <= TC_LANGS; i++) { press(TC_BTN_A); CHECK_EQ(tc_kbd_probe(11), (l + i) % TC_LANGS); }
                        CHECK_EQ(tc_kbd_probe(9), 0);
                        press(TC_BTN_RIGHT);
                        if ((k + 1) % cols == 0) press(TC_BTN_DOWN);
                        continue;
                    }
                    const int before = tc_kbd_probe(9);
                    press(TC_BTN_A);
                    if (tc_kbd_probe(9) == before) printf("language %d, board %d, page %d: key %d types nothing\n", l, b, p, k);
                    CHECK(tc_kbd_probe(9) == before + 1);
                    press(TC_BTN_B);
                    press(TC_BTN_RIGHT);
                    if ((k + 1) % cols == 0) press(TC_BTN_DOWN);
                }
                lang_pages += on_page;
                press(TC_BTN_SELECT);
            }
            CHECK_EQ(tc_kbd_probe(5), pages);
            CHECK_EQ(lang_pages, 1);
            press(TC_BTN_Y);
            for (int p = 0; p < pages; p++) {
                for (int k = 0; k < tc_kbd_probe(0) * tc_kbd_probe(1); k++) {
                    const int before = tc_kbd_probe(9);
                    if (!tc_kbd_probe(12)) press(TC_BTN_A);
                    if (tc_kbd_probe(9) > before) press(TC_BTN_B);
                    else if (!tc_kbd_probe(12)) printf("language %d, board %d: key %d of page %d has no upper case glyph\n", l, b, k, p), test_failures++;
                    press(TC_BTN_RIGHT);
                    if ((k + 1) % tc_kbd_probe(0) == 0) press(TC_BTN_DOWN);
                }
                press(TC_BTN_SELECT);
            }
            press(TC_BTN_START);
            tc_kbd(NULL, 0);
        }
    }
    tc_set_lang(TC_LANG_EN);
    lang = TC_LANG_EN;
}

static void test_hints(void) {
    for (int l = 0; l < TC_LANGS; l++) {
        lang = l;
        tc_font(0);
        CHECK(tc_text_width(tr(S_KBD_HINT, 0)) <= 126);
        CHECK(strchr(tr(S_KBD_HINT, 0), '\n') == NULL);
        const char *full = tr(S_KBD_HINT, 1);
        CHECK(strchr(full, '\n') != NULL);
        char line[96];
        for (const char *p = full; *p; ) {
            int n = 0;
            while (p[n] && p[n] != '\n') { line[n] = p[n]; n++; }
            line[n] = 0;
            if (tc_text_width(line) > 224 - 8) printf("language %d: the hint line %s is %d px\n", l, line, tc_text_width(line));
            CHECK(tc_text_width(line) <= 224 - 8);
            p += n + (p[n] == '\n');
        }
    }
    lang = TC_LANG_EN;
}

static void test_small_layout(void) {
    static const int PAGES[TC_LANGS] = { 4, 6, 6, 6, 5, 5, 5, 5, 12 };
    start(TB_SMALL);
    CHECK_EQ(tc_phys_w(), 128); CHECK_EQ(tc_phys_h(), 64);
    for (int l = 0; l < TC_LANGS; l++) {
        tc_set_lang(l);
        lang = l;
        open_kbd("Name", "", 12, 0);
        CHECK_EQ(tc_kbd_probe(10), 1);
        const int kana = l == TC_LANG_JA;
        CHECK_EQ(tc_kbd_probe(13), kana ? 16 : 12);
        CHECK_EQ(tc_kbd_probe(1), kana ? 2 : 3);
        CHECK_EQ(tc_kbd_probe(7), kana ? 16 : 11);
        CHECK(tc_kbd_probe(0) >= 6);
        CHECK(tc_kbd_probe(3) <= tc_kbd_probe(4));
        CHECK(tc_kbd_probe(4) + 10 <= 64);
        const int first = tc_kbd_probe(5);
        CHECK_EQ(first, PAGES[l]);
        press(TC_BTN_START);
        tc_kbd(NULL, 0);
    }
    tc_set_lang(TC_LANG_EN);
    lang = TC_LANG_EN;
    open_kbd("Name", "", 12, 0);
    char t[16];
    int n;
    const int per = tc_kbd_probe(0) * tc_kbd_probe(1);
    CHECK(per >= 18 && 2 * per >= 32 && per == 30);
    press(TC_BTN_SELECT); press(TC_BTN_SELECT);
    press(TC_BTN_A);
    finish(t, sizeof t, &n);
    CHECK(!strcmp(t, "0"));
    open_kbd("Name", "", 12, 0);
    press(TC_BTN_SELECT); press(TC_BTN_A);
    finish(t, sizeof t, &n);
    CHECK(t[0] == "abcdefghijklmnopqrstuvwxyz.,'-?!"[per]);
}

static void test_language_key(void) {
    static const char *const FIRST[TC_LANGS] = { "a", "\xD0\xB0", "\xD0\xB0", "a", "a", "a", "a", "a", "\xE3\x81\x82" };
    for (int b = 0; b < TB_COUNT; b++) {
        start(b);
        for (int i = 0; i < TC_LANGS; i++) {
            open_kbd("Name", "", 12, 0);
            CHECK_EQ(tc_kbd_probe(11), i);
            const int pages = tc_kbd_probe(5);
            for (int p = 1; p < pages; p++) press(TC_BTN_SELECT);
            press(TC_BTN_UP); press(TC_BTN_LEFT);
            CHECK(tc_kbd_probe(12));
            press(TC_BTN_A);
            CHECK_EQ(tc_kbd_probe(11), (i + 1) % TC_LANGS);
            press(TC_BTN_SELECT);
            press(TC_BTN_A);
            char t[16];
            int n;
            finish(t, sizeof t, &n);
            CHECK(n >= 1 && !memcmp(t, FIRST[(i + 1) % TC_LANGS], strlen(FIRST[(i + 1) % TC_LANGS])));
        }
        open_kbd("Name", "", 12, TC_KBD_DIGITS);
        CHECK(!tc_kbd_probe(12)); press(TC_BTN_UP); press(TC_BTN_LEFT); CHECK(!tc_kbd_probe(12));
        press(TC_BTN_START);
        tc_kbd(NULL, 0);
    }
}

static void shot(const char *tag, int l) {
    char path[96];
    snprintf(path, sizeof path, "build/kbd/kbd-%s%s%s-%dx%d.bin", tc_lang_code(l), *tag ? "-" : "", tag, tc_phys_w(), tc_phys_h());
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(tc_screen(), 1, (size_t)tc_phys_bytes(), f); fclose(f); }
}

static void test_longest_text(void) {
    static char t[4 * 255 + 1];
    for (int b = 0; b < TB_COUNT; b += 2) {
        start(b);
        open_kbd("Long text", "", 1000, 0);
        for (int i = 0; i < 256; i++) {
            tc_kbd_key(0x4E2D);
            if (i % 8 == 7) step(17);
        }
        shot("long", TC_LANG_EN);
        int n;
        finish(t, sizeof t, &n);
        CHECK_EQ(n, 255 * 3);
        CHECK(!memcmp(t + n - 3, "\xE4\xB8\xAD", 3));
    }
}

static void test_shots(void) {
    static const char *const PROMPTS[TC_LANGS] = { "Your name", "Ваше имя", "Ваше ім'я", "你的名字", "Tu nombre", "Seu nome", "Dein Name", "Ton nom", "お名前" };
    static const char *const NAMES[TC_LANGS] = { "Anna", "Анна", "Оля", "小明", "Ana", "Ana", "Anna", "Anne", "あや" };
    for (int b = 0; b < TB_COUNT; b++)
        for (int l = 0; l < TC_LANGS; l++) {
            start(b);
            tc_set_lang(l);
            lang = l;
            open_kbd(PROMPTS[l], NAMES[l], 12, 0);
            press(TC_BTN_RIGHT); press(TC_BTN_RIGHT); press(TC_BTN_DOWN);
            shot("", l);
            press(TC_BTN_START);
            tc_kbd(NULL, 0);
        }
    for (int b = 0; b < TB_COUNT; b += 2)
        for (int l = 0; l < TC_LANGS; l++) {
            start(b);
            tc_set_lang(l);
            lang = l;
            open_kbd(PROMPTS[l], NAMES[l], 12, 0);
            press(TC_BTN_SELECT);
            shot("p2", l);
            for (int p = tc_kbd_probe(5) - 2; p > 0; p--) press(TC_BTN_SELECT);
            press(TC_BTN_UP); press(TC_BTN_LEFT);
            shot("lang", l);
            press(TC_BTN_START);
            tc_kbd(NULL, 0);
        }
    tc_set_lang(TC_LANG_EN);
    lang = TC_LANG_EN;
}

void test_kbd(void) {
    test_open_and_freeze();
    test_type_delete_case_page();
    test_cancel_and_second_asks();
    test_limits_and_flags();
    test_host_keys();
    test_hints();
    test_small_layout();
    test_language_key();
    test_languages();
    test_shots();
    test_longest_text();
    tb_use(TB_LS027B7DH01);
}
