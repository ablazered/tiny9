#include "boards.h"
#include <stdio.h>
#include <stdlib.h>
#include "run_host.h"
#include "tc_state.h"
#include "help.h"
#include "board.h"
#include "../build/help/cases.h"

static uint32_t clock_ms = 5000000;

static void select_board(int i) {
    CHECK_EQ(tb_select(i), 0);
    tc_set_screen(tc_phys_w(), tc_phys_h());
}

static const tc_help_text *running(void) { return tc_help_running(); }

static void test_source_heads(void) {
    for (size_t i = 0; i < sizeof HEAD_CASES / sizeof HEAD_CASES[0]; i++) {
        tc_help_text t;
        tc_help_from_source(&t, HEAD_CASES[i].src, (uint32_t)strlen(HEAD_CASES[i].src));
        if (strcmp(t.how, HEAD_CASES[i].how) || strcmp(t.controls, HEAD_CASES[i].controls))
            printf("  head case %zu: how '%s' controls '%s'\n", i, t.how, t.controls);
        CHECK(!strcmp(t.how, HEAD_CASES[i].how));
        CHECK(!strcmp(t.controls, HEAD_CASES[i].controls));
        CHECK_EQ(t.cut, 0);
    }
}

static void test_made_with(void) {
    tc_help_text t;
    const char *a = "-- made-with: Example Tool 1.0\n--   (CLI)\n-- how: x\n";
    tc_help_from_source(&t, a, (uint32_t)strlen(a));
    CHECK(!strcmp(t.made, "Example Tool 1.0 (CLI)"));
    CHECK(!strcmp(t.how, "x"));
    CHECK_EQ(t.cut, 0);
    const char *b = "-- made-with: 123456789012345678901234567890123456789012345678\n";
    tc_help_from_source(&t, b, (uint32_t)strlen(b));
    CHECK_EQ(strlen(t.made), 48);
    const char *c = "-- made-with: 1234567890123456789012345678901234567890123456789\n";
    tc_help_from_source(&t, c, (uint32_t)strlen(c));
    CHECK_EQ(t.made[0], 0);
    CHECK_EQ(t.cut, TC_HELP_MADE);
    const char *d = "-- unknown-key: x\n-- made-with: M\n";
    tc_help_from_source(&t, d, (uint32_t)strlen(d));
    CHECK(!strcmp(t.made, "M"));
}

/* `-- shelf: Game Boy`: one line, trimmed, the first one wins; over 32 bytes it is dropped and said so; it is no text of How to play */
static void test_shelf(void) {
    tc_help_text t;
    const char *a = "-- how: x\n-- shelf:   Game Boy  \n-- controls: A=go\n";
    tc_help_from_source(&t, a, (uint32_t)strlen(a));
    CHECK(!strcmp(t.shelf, "Game Boy"));
    CHECK(!strcmp(t.how, "x") && !strcmp(t.controls, "A=go"));
    CHECK_EQ(t.cut, 0);
    const char *b = "-- shelf: ZX\n--   Spectrum\n";
    tc_help_from_source(&t, b, (uint32_t)strlen(b));
    CHECK(!strcmp(t.shelf, "ZX Spectrum"));
    const char *c = "-- shelf: 12345678901234567890123456789012\n";
    tc_help_from_source(&t, c, (uint32_t)strlen(c));
    CHECK_EQ(strlen(t.shelf), 32);
    const char *d = "-- shelf: 123456789012345678901234567890123\n";
    tc_help_from_source(&t, d, (uint32_t)strlen(d));
    CHECK_EQ(t.shelf[0], 0);
    CHECK_EQ(t.cut, TC_HELP_SHELF);
}

static void test_source_limits(void) {
    char src[1400], *p = src;
    p += sprintf(p, "-- how: ");
    for (int i = 0; i < 479; i++) *p++ = 'x';
    p += sprintf(p, "\xd0\xb4\n-- controls: A=x\nx = 1\n");
    tc_help_text t;
    tc_help_from_source(&t, src, (uint32_t)strlen(src));
    CHECK_EQ(strlen(t.how), 479);
    CHECK_EQ(t.cut, TC_HELP_HOW);
    CHECK(!strcmp(t.controls, "A=x"));
    char late[5200];
    memset(late, ' ', sizeof late);
    memcpy(late, "--\n", 3);
    strcpy(late + 5000, "\n-- how: late\n");
    tc_help_from_source(&t, late, (uint32_t)strlen(late));
    CHECK(!t.how[0]);
}

static const char GAME[] =
    "-- how: Stars fall.\n--   Do not touch the rocks.\n-- controls: A=jump B=fire\n"
    "function _init() end function _update() end function _draw() cls(0) end\n";

static void test_running_texts(void) {
    run(GAME);
    CHECK(!strcmp(running()->how, "Stars fall.\nDo not touch the rocks."));
    CHECK(!strcmp(running()->controls, "A=jump B=fire"));
    CHECK_EQ(tc_help_present(), TC_HELP_HOW | TC_HELP_CONTROLS);
    run("function _draw() end");
    CHECK_EQ(tc_help_present(), 0);
    run("-- how: only this\nfunction _draw() end");
    CHECK_EQ(tc_help_present(), TC_HELP_HOW);
    run("-- goal: not a help text\nfunction _draw() end");
    CHECK_EQ(tc_help_present(), 0);
}

static void test_controls_call(void) {
    run("-- controls: A=jump B=fire\nfunction _init() controls{A = 'new', ['left/right'] = 'move', up = 5} end function _draw() end");
    CHECK(!strcmp(running()->controls, "left/right=move\nup=5\nA=new"));
    run("-- controls: A=jump\nfunction _init() controls('A=x B=y') end function _draw() end");
    CHECK(!strcmp(running()->controls, "A=x B=y"));
    run("-- controls: A=jump\nfunction _init() controls{} end function _draw() end");
    CHECK(!running()->controls[0]);
    run("-- controls: A=jump\nfunction _init() controls{A = 'x'} controls() end function _draw() end");
    CHECK(!strcmp(running()->controls, "A=jump"));
    run("function _init() controls(42) end function _draw() end");
    CHECK(!running()->controls[0]);
    char big[400] = "function _init() controls('";
    for (int i = 0; i < 300; i++) strcat(big, "z");
    strcat(big, "') end function _draw() end");
    run(big);
    CHECK_EQ(strlen(running()->controls), 240);
    CHECK_EQ(running()->cut, TC_HELP_CONTROLS);
}

static void test_has_lua(void) {
    run("function _init() dset(0, has('music') and 1 or 0) dset(1, has('mouse') and 1 or 0) dset(2, has('rectfill') and 1 or 0) dset(3, has('') and 1 or 0)"
        " dset(4, has('Sound') and 1 or 0) end function _draw() end");
    CHECK_EQ(slot(0), 1);
    CHECK_EQ(slot(1), 0);
    CHECK_EQ(slot(2), 1);
    CHECK_EQ(slot(3), 0);
    CHECK_EQ(slot(4), 1);
}

static void test_has_boards(void) {
    static const char *const built_in[] = { "sound", "music", "save", "sheet", "array", "algo", "fx", "data", "Music", "SHEET" };
    static const char *const absent[] = { "mouse", "touch", "keyboard", "pointer", "mic", "modem", "wifi", "rectfill", "btn", "", "musi", "musicc", "p8" };
    for (int b = 0; b < TB_COUNT; b++) {
        select_board(b);
        for (size_t i = 0; i < sizeof built_in / sizeof built_in[0]; i++) CHECK_EQ(tc_has(built_in[i]), 1);
        for (size_t i = 0; i < sizeof absent / sizeof absent[0]; i++) CHECK_EQ(tc_has(absent[i]), 0);
        CHECK_EQ(tc_has(NULL), 0);
        for (size_t i = 0; i < sizeof built_in / sizeof built_in[0]; i++) { const char c = built_in[i][0], d = built_in[i][1]; CHECK_EQ(tc_has_wasm(built_in[i]), !(c == 'd' || c == 'f' || (c == 'a' && d == 'r') || d == 'h' || d == 'H')); }
        for (size_t i = 0; i < sizeof absent / sizeof absent[0]; i++) CHECK_EQ(tc_has_wasm(absent[i]), 0);
    }
    select_board(TB_LS027B7DH01);
}

static int launch(const char *file) {
    char path[96];
    snprintf(path, sizeof path, "build/%s", file);
    uint32_t n;
    uint8_t *cart = slurp(path, &n);
    tc_set_scale(1);
    int r = tc_cart_launch(cart, n);
    for (uint32_t t = 0; t < 70; t += 17) tc_advance(clock_ms += 17);
    free(cart);
    return r;
}

static void test_cart_texts(void) {
    CHECK_EQ(launch("help/help_cart.t9"), 0);
    CHECK(!strcmp(running()->how, "From the flag"));
    CHECK(!strcmp(running()->controls, "left/right=move A=jump"));
    CHECK_EQ(launch("help/help_wasm.t9"), 0);
    CHECK(!strcmp(running()->how, "H\nline two"));
    CHECK(!strcmp(running()->controls, "A=\xd0\xbf\xd1\x80\xd1\x8b\xd0\xb6\xd0\xbe\xd0\xba"));
    CHECK_EQ(launch("launch/prog_wasm.t9"), 0);
    CHECK_EQ(tc_help_present(), 0);
    CHECK_EQ(launch("launch/prog_plain.t9"), 0);
    CHECK_EQ(tc_help_present(), 0);
    CHECK_EQ(launch("launch/data_ok.t9"), 0);
    CHECK_EQ(tc_help_present(), 0);
    CHECK_EQ(launch("help/data_help.t9"), 0);
    CHECK(!strcmp(running()->how, "Data how"));
    CHECK_EQ(launch("launch/prog_badwasm.t9") != 0, 1);
    CHECK_EQ(tc_help_present(), 0);
}

static uint32_t phys_hash(void) {
    uint32_t h = 2166136261u;
    const uint8_t *s = tc_screen();
    for (int i = 0; i < tc_phys_bytes(); i++) h = (h ^ s[i]) * 16777619u;
    return h;
}

static void save_png_source(const char *name) {
    char path[160];
    snprintf(path, sizeof path, "build/help/%s-%dx%d.bin", name, tc_phys_w(), tc_phys_h());
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(tc_screen(), 1, (size_t)tc_phys_bytes(), f); fclose(f); }
}

static const tc_help_text SAMPLE = {
    "Rocks fall faster each level.\nCoins give a bonus; three lives.\nThe door opens when all the stars are taken.\nAn extra long word: supercalifragilisticexpialidocious_and_more_and_more.",
    "left/right=move\nA=jump B=fire\nup=climb a ladder; hold it to grab the rope again\nstart=pause select=map x=bomb\ndpad=free look", 0, "", "", "", "", "" };

/* Golden screen hashes per board profile, at the top and bottom scroll positions. */
static const uint32_t GOLDEN[3][2] = { { 0x2100beb0u, 0x2100beb0u }, { 0xa16180b7u, 0xa16180b7u }, { 0xd73e03adu, 0x9f2961f5u } };

static void test_screen(void) {
    for (int b = 0; b < TB_COUNT; b++) {
        select_board(b);
        int page = 0;
        tc_cls(1);
        int max = tc_help_draw(&SAMPLE, 0, &page);
        tc_present((uint8_t *)tc_screen());
        uint32_t top = phys_hash();
        char name[40];
        snprintf(name, sizeof name, "help-%s", (*tb(b)).id);
        save_png_source(name);
        int again = tc_help_draw(&SAMPLE, 0, NULL);
        tc_present((uint8_t *)tc_screen());
        CHECK_EQ(again, max);
        CHECK_EQ(phys_hash(), top);
        CHECK(page >= 4);
        if (b == TB_SMALL) CHECK(max > 0);
        tc_help_draw(&SAMPLE, 1000, NULL);
        tc_present((uint8_t *)tc_screen());
        uint32_t end = phys_hash();
        snprintf(name, sizeof name, "help-%s-end", (*tb(b)).id);
        save_png_source(name);
        if (max > 0) CHECK(end != top);
        else CHECK_EQ(end, top);
        if (max > 0) { tc_help_draw(&SAMPLE, max - 1, NULL); tc_present((uint8_t *)tc_screen()); CHECK(phys_hash() != end); }
        if (GOLDEN[b][0] != top || GOLDEN[b][1] != end) { printf("  GOLDEN %s: { 0x%08xu, 0x%08xu } (max scroll %d, page %d)\n", (*tb(b)).id, top, end, max, page); test_failures++; }
    }
    select_board(TB_LS027B7DH01);
}

static void test_screen_state(void) {
    select_board(TB_LS027B7DH01);
    tc_set_screen(400, 240);
    tc_font(2); tc_color(0); tc_camera(7, 9); tc_clip(10, 10, 20, 20); tc_fillp(2);
    tc_help_draw(&SAMPLE, 0, NULL);
    CHECK_EQ(tc_font(-1), 2);
    CHECK_EQ(tc.color, 0);
    CHECK_EQ(tc.cam_x, 7);
    CHECK_EQ(tc.clip_x1, 30);
    CHECK_EQ(tc.pat[0], 0xAA);
    tc_color(1); tc_clip_reset(); tc_camera(0, 0); tc_fillp(0); tc_font(0);
}

static void test_screen_controls(void) {
    select_board(TB_LS027B7DH01);
    run("-- how: Go.\n-- controls: A=jump\nfunction _init() end function _update() if btn(5) then controls{A = 'fire', up = 'aim'} end end function _draw() end");
    tc_set_screen(400, 240);
    tc_help_draw(running(), 0, NULL);
    tc_present((uint8_t *)tc_screen());
    uint32_t before = phys_hash();
    step(TC_BTN_B, tc_frame() + 2);
    CHECK(!strcmp(running()->controls, "up=aim\nA=fire"));
    tc_set_screen(400, 240);
    tc_help_draw(running(), 0, NULL);
    tc_present((uint8_t *)tc_screen());
    uint32_t after = phys_hash();
    CHECK(before != after);
    tc_help_text manual = { "Go.", "up=aim\nA=fire", 0, "", "", "", "", "" };
    tc_help_draw(&manual, 0, NULL);
    tc_present((uint8_t *)tc_screen());
    CHECK_EQ(phys_hash(), after);
    tc_help_draw(&(tc_help_text){ "", "", 0, "", "", "", "", "" }, 0, NULL);
    CHECK(count_ink() > 0);
}

static void tap(uint32_t mask) {
    tc_set_buttons(mask);
    tc_advance(clock_ms += 34);
    tc_set_buttons(0);
    tc_advance(clock_ms += 34);
}

static void test_menu_screen(void) {
    for (int b = 0; b < TB_COUNT; b++) {
        select_board(b);
        run("-- how: Run, jump, collect everything; the long text scrolls on a small screen and ends here.\n-- controls: A=jump B=fire\n"
            "function _init() end function _update() end function _draw() cls(0) end");
        tc_set_buttons(0);
        tc_advance(clock_ms += 34);
        tc_host_menu_request();
        CHECK_EQ(tc_advance(clock_ms += 34), 1);
        uint32_t menu = phys_hash();
        char name[40];
        snprintf(name, sizeof name, "menu-%s", (*tb(b)).id);
        save_png_source(name);
        tap(TC_BTN_UP); tap(TC_BTN_UP);
        uint32_t last = phys_hash();
        CHECK(last != menu);
        snprintf(name, sizeof name, "menu-last-%s", (*tb(b)).id);
        save_png_source(name);
        tap(TC_BTN_A);
        uint32_t help = phys_hash();
        CHECK(help != last);
        snprintf(name, sizeof name, "menu-help-%s", (*tb(b)).id);
        save_png_source(name);
        for (int i = 0; i < 6; i++) tap(TC_BTN_DOWN);
        tap(TC_BTN_B);
        CHECK_EQ(phys_hash(), last);
        tap(TC_BTN_A);
        CHECK_EQ(phys_hash(), help);
        tap(TC_BTN_START);
        tap(TC_BTN_B);
        uint32_t u = tc_frame();
        tc_advance(clock_ms += 100);
        CHECK(tc_frame() > u);
        tc_host_menu_request();
        tc_advance(clock_ms += 34);
        tap(TC_BTN_UP); tap(TC_BTN_UP); tap(TC_BTN_A);
        tc_host_menu_request();
        tc_advance(clock_ms += 34);
        u = tc_frame();
        tc_advance(clock_ms += 100);
        CHECK(tc_frame() > u);
    }
    select_board(TB_LS027B7DH01);
}

static void test_menu_pages(void) {
    for (int b = 0; b < TB_COUNT; b++) {
        select_board(b);
        CHECK_EQ(launch("help/help_cart.t9"), 0);
        CHECK(!strcmp(running()->made, "Example Tool 1.0 (CLI)"));
        uint32_t seen[4 * TC_LANGS], n = 0;
        for (int lang = 0; lang < TC_LANGS; lang++) {
            char name[48];
            tc_set_lang(lang);
            tc_host_menu_request();
            tc_advance(clock_ms += 34);
            seen[n++] = phys_hash();
            snprintf(name, sizeof name, "menu-%s", tc_lang_code(lang));
            save_png_source(name);
            for (int i = 0; i < 3; i++) tap(TC_BTN_DOWN);
            tap(TC_BTN_A);
            seen[n++] = phys_hash();
            snprintf(name, sizeof name, "settings-%s", tc_lang_code(lang));
            save_png_source(name);
            tap(TC_BTN_B);
            tap(TC_BTN_DOWN); tap(TC_BTN_DOWN); tap(TC_BTN_A);
            seen[n++] = phys_hash();
            snprintf(name, sizeof name, "about-game-%s", tc_lang_code(lang));
            save_png_source(name);
            tap(TC_BTN_RIGHT);
            seen[n++] = phys_hash();
            snprintf(name, sizeof name, "about-console-%s", tc_lang_code(lang));
            save_png_source(name);
            tap(TC_BTN_B);
            tc_host_menu_request();
            tc_advance(clock_ms += 34);
        }
        for (uint32_t i = 0; i < n; i++)
            for (uint32_t j = i + 1; j < n; j++) CHECK(seen[i] != seen[j]);
    }
    tc_set_lang(TC_LANG_RU);
    select_board(TB_LS027B7DH01);
}

void test_help(void) {
    tc_set_lang(1);                                    /* The golden screen hashes are for the Russian texts. */
    test_source_heads();
    test_source_limits();
    test_made_with();
    test_shelf();
    test_running_texts();
    test_controls_call();
    test_has_lua();
    test_has_boards();
    test_cart_texts();
    test_screen();
    test_screen_state();
    test_screen_controls();
    test_menu_screen();
    test_menu_pages();
    tc_set_lang(0);
}
