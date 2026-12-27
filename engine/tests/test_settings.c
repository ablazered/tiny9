#include "test.h"
#include "tc_state.h"
#include "help.h"

enum { KEYS = 16 };
static struct { char key[40]; int v; } store[KEYS];
static const char *prog_id = "";
static int stores;

const char *tc_program_id(void) { return prog_id; }
int tc_host_setting_load(const char *key, int max) {
    for (int i = 0; i < KEYS; i++) if (!strcmp(store[i].key, key) && store[i].v <= max) return store[i].v;
    return -1;
}
void tc_host_setting_store(const char *key, int v) {
    stores++;
    for (int i = 0; i < KEYS; i++) if (!strcmp(store[i].key, key) || !store[i].key[0]) { snprintf(store[i].key, sizeof store[i].key, "%s", key); store[i].v = v; return; }
}
static int stored(const char *key) { return tc_host_setting_load(key, 99); }

static uint32_t now;
static void p_draw(void) { tc_cls(0); }
static const tc_program prog = { NULL, NULL, p_draw };
static uint32_t tap(uint32_t m) { tc_set_buttons(m); now += 17; tc_advance(now); tc_set_buttons(0); now += 17; return tc_advance(now); }
static void start(const char *header, const char *id) {
    prog_id = id;
    tc_set_buttons(0);
    tc_input_latch();
    tc_help_begin(header, (uint32_t)strlen(header));
    tc_run(&prog);
    now = 1000;
    tc_advance(now);
}
static void open_menu(void) { tc_host_menu_request(); tap(0); }
static void close_menu(void) { tc_host_menu_request(); tap(0); }
static void open_settings(void) { open_menu(); for (int i = 0; i < 3; i++) tap(TC_BTN_DOWN); tap(TC_BTN_A); }

static int16_t pcm[4096];
static uint32_t hash(void) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < 4096; i++) { h ^= (uint16_t)pcm[i]; h *= 16777619u; }
    return h;
}
static int peak(void) { int p = 0; for (int i = 0; i < 4096; i++) { int a = pcm[i] < 0 ? -pcm[i] : pcm[i]; p = a > p ? a : p; } return p; }
static void render(int with_music, int with_sfx) {
    tc_audio_reset();
    if (with_music) tc_music_play("t120 l4 o4 c e g", 16, 1);
    if (with_sfx) tc_tone(660, 2000, TC_WAVE_SQ50, 200);
    tc_audio_render(pcm, 4096);
}

static void test_mixer_classes(void) {
    start("", "");
    tc_set_music_volume(10); tc_set_sfx_volume(10);
    render(1, 0); uint32_t music_only = hash(); int music_peak = peak();
    render(0, 1); uint32_t sfx_only = hash(); int sfx_peak = peak();
    render(1, 1); uint32_t both = hash();
    CHECK(music_peak > 0 && sfx_peak > 0 && both != music_only && both != sfx_only);
    tc_set_sfx_volume(0);
    render(1, 1); CHECK_EQ(hash(), music_only);
    render(0, 1); CHECK_EQ(peak(), 0);
    tc_set_sfx_volume(10); tc_set_music_volume(0);
    render(1, 1); CHECK_EQ(hash(), sfx_only);
    render(1, 0); CHECK_EQ(peak(), 0);
    tc_set_music_volume(5);
    render(1, 0); CHECK(peak() <= music_peak / 2 + 1 && peak() >= music_peak / 2 - 400);
    render(0, 1); CHECK_EQ(hash(), sfx_only);
    tc_set_music_volume(10); tc_set_sfx_volume(5); tc_set_volume(5);
    render(0, 1); CHECK(peak() <= sfx_peak / 4 + 2 && peak() >= sfx_peak / 4 - 400);
    tc_set_volume(10); tc_set_sfx_volume(99);
    CHECK_EQ(tc_sfx_volume(), 10);
    tc_set_music_volume(-4);
    CHECK_EQ(tc_music_volume(), 0);
    tc_set_music_volume(10);
    render(1, 1); CHECK_EQ(hash(), both);
    tc_audio_reset();
}

static void test_levels_stored(void) {
    start("", "");
    int before = stores;
    tc_set_music_volume(3); tc_set_sfx_volume(7);
    CHECK_EQ(stores - before, 2);
    CHECK_EQ(stored("music"), 3);
    CHECK_EQ(stored("sfx"), 7);
    tc_set_music_volume(10); tc_set_sfx_volume(10);
}

static void test_difficulty_declared(void) {
    start("-- name: x\n-- difficulty: easy normal hard\n-- how: g\n", "d1");
    CHECK_EQ(tc_difficulty_count(), 3);
    CHECK_EQ(tc_difficulty(), 1);
    CHECK_EQ(tc_help_present(), TC_HELP_HOW);
    start("-- difficulty: Лёгко, Обычно,  Сложно\n", "d1b");
    CHECK_EQ(tc_difficulty_count(), 3);
    CHECK_EQ(strcmp(tc_help_running()->diff, "Лёгко Обычно Сложно"), 0);
    start("-- difficulty: easy hard\n", "d1c");
    CHECK_EQ(tc_difficulty(), 0);
    start("-- difficulty: a b c d e\n", "d1d");
    CHECK_EQ(tc_difficulty(), 2);
    for (int bad = 0; bad < 3; bad++) {
        start(bad == 0 ? "-- difficulty: only\n" : bad == 1 ? "-- difficulty: a b c d e f\n" : "-- difficulty: easy waytoolongnameforamenu\n", "d1e");
        CHECK_EQ(tc_difficulty_count(), 0);
        CHECK_EQ(tc_help_running()->cut, TC_HELP_DIFF);
    }
    start("-- how: g\n", "d1f");
    CHECK_EQ(tc_help_running()->cut, 0);
    tc_set_difficulty(2);
    CHECK_EQ(tc_difficulty(), 0);
}

static void test_difficulty_menu(void) {
    start("-- difficulty: easy normal hard\n", "d2");
    int before = stores;
    tc_difficulty();
    open_settings();
    tap(TC_BTN_RIGHT);
    CHECK_EQ(tc_difficulty(), 2);
    CHECK_EQ(stored("diff:d2"), 2);
    tap(TC_BTN_RIGHT);
    CHECK_EQ(tc_difficulty(), 0);
    tap(TC_BTN_LEFT);
    CHECK_EQ(tc_difficulty(), 2);
    tap(TC_BTN_A);
    CHECK_EQ(tc_difficulty(), 0);
    tap(TC_BTN_RIGHT);
    CHECK_EQ(stores - before, 5);
    CHECK_EQ(tc_difficulty(), 1);
    close_menu();
    start("-- difficulty: easy normal hard\n", "d2");
    CHECK_EQ(tc_difficulty(), 1);
    tc_set_difficulty(2);
    start("-- difficulty: easy normal hard\n", "d2");
    CHECK_EQ(tc_difficulty(), 2);
    start("-- difficulty: easy normal hard\n", "other");
    CHECK_EQ(tc_difficulty(), 1);
    start("-- difficulty: easy hard\n", "d2");
    CHECK_EQ(tc_difficulty(), 0);
    start("-- difficulty: easy normal hard\n", "");
    tc_set_difficulty(2);
    CHECK_EQ(tc_difficulty(), 2);
    CHECK_EQ(stored("diff:"), -1);
    tc_set_difficulty(9);
    CHECK_EQ(tc_difficulty(), 2);
    tc_set_difficulty(-9);
    CHECK_EQ(tc_difficulty(), 0);
}

static void test_menu_rows(void) {
    start("", "");
    tc_set_volume(10); tc_set_music_volume(10); tc_set_sfx_volume(10);
    open_settings();
    tap(TC_BTN_LEFT);
    CHECK_EQ(tc_volume(), 9);
    CHECK_EQ(tc_music_volume(), 10);
    tap(TC_BTN_DOWN); tap(TC_BTN_LEFT); tap(TC_BTN_LEFT);
    CHECK_EQ(tc_music_volume(), 8);
    CHECK_EQ(stored("music"), 8);
    tap(TC_BTN_DOWN); tap(TC_BTN_RIGHT); tap(TC_BTN_LEFT);
    CHECK_EQ(tc_sfx_volume(), 9);
    CHECK_EQ(stored("sfx"), 9);
    CHECK_EQ(tc_volume(), 9);
    CHECK_EQ(tc_difficulty(), 0);
    close_menu();
    tc_set_volume(10); tc_set_music_volume(10); tc_set_sfx_volume(10);
}

static uint32_t screen_hash(void) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < tc_phys_bytes(); i++) { h ^= tc_screen()[i]; h *= 16777619u; }
    return h;
}

static void test_language_and_about(void) {
    start("", "lang");
    CHECK_EQ(tc_lang(), 0);
    open_settings();
    for (int i = 0; i < 4; i++) tap(TC_BTN_DOWN);
    uint32_t en = screen_hash();
    tap(TC_BTN_A);
    CHECK_EQ(tc_lang(), 1);
    CHECK_EQ(stored("lang"), 1);
    CHECK(screen_hash() != en);
    tap(TC_BTN_LEFT);
    CHECK_EQ(tc_lang(), 0);
    CHECK_EQ(stored("lang"), 0);
    tap(TC_BTN_LEFT);
    CHECK_EQ(tc_lang(), TC_LANGS - 1);
    CHECK_EQ(stored("lang"), TC_LANGS - 1);
    tap(TC_BTN_RIGHT);
    CHECK_EQ(tc_lang(), 0);
    for (int i = 1; i < TC_LANGS; i++) {
        tap(TC_BTN_RIGHT);
        CHECK_EQ(tc_lang(), i);
        CHECK_EQ(stored("lang"), i);
    }
    tap(TC_BTN_START);
    CHECK_EQ(tc_lang(), 0);
    tap(TC_BTN_B);
    CHECK_EQ(screen_hash() == en, 0);
    close_menu();

    start("", "about");
    open_menu();
    for (int i = 0; i < 5; i++) tap(TC_BTN_DOWN);
    uint32_t menu = screen_hash();
    tap(TC_BTN_A);
    uint32_t game = screen_hash();
    CHECK(game != menu);
    tap(TC_BTN_RIGHT);
    uint32_t console = screen_hash();
    CHECK(console != game);
    tap(TC_BTN_LEFT);
    CHECK_EQ(screen_hash(), game);
    tap(TC_BTN_B);
    CHECK_EQ(screen_hash(), menu);
    close_menu();

    start("-- made-with: Example Tool 1.0 (CLI)\n", "about");
    open_menu();
    for (int i = 0; i < 5; i++) tap(TC_BTN_DOWN);
    tap(TC_BTN_A);
    CHECK(screen_hash() != game);
    close_menu();
}

static void test_difficulty_unused(void) {
    tc_set_volume(10);
    start("-- difficulty: easy normal hard\n", "du");
    CHECK_EQ(tc_difficulty_used(), 0);
    open_settings();
    tap(TC_BTN_LEFT);
    CHECK_EQ(tc_volume(), 9);
    close_menu();
    tc_difficulty();
    CHECK_EQ(tc_difficulty_used(), 1);
    open_settings();
    tap(TC_BTN_RIGHT);
    CHECK_EQ(tc_volume(), 9);
    CHECK_EQ(stored("diff:du"), 2);
    close_menu();
    start("-- difficulty: easy hard\nlocal lives = ({5, 3})[difficulty() + 1]\n", "du2");
    CHECK_EQ(tc_difficulty_used(), 1);
    start("-- difficulty: easy normal hard\n", "du");
    CHECK_EQ(tc_difficulty_used(), 0);
    tc_set_volume(10);
}

static void reads_update(void) { (void)tc_difficulty(); }
static const tc_program reader = { NULL, reads_update, p_draw };
static void test_difficulty_next_game(void) {
    start("-- difficulty: easy normal hard\n", "ng");
    tc_difficulty();
    CHECK_EQ(tc_difficulty_next_game(), 0);
    open_settings();
    tap(TC_BTN_RIGHT);
    close_menu();
    for (int i = 0; i < 20; i++) tap(0);
    CHECK_EQ(tc_difficulty_next_game(), 0);
    for (int i = 0; i < 20; i++) tap(0);
    CHECK_EQ(tc_difficulty_next_game(), 1);
    CHECK_EQ(stored("diffnext:ng"), 1);
    start("-- difficulty: easy normal hard\n", "ng");
    CHECK_EQ(tc_difficulty_next_game(), 1);
    start("-- difficulty: easy normal hard\n", "ng2");
    CHECK_EQ(tc_difficulty_next_game(), 0);

    prog_id = "rd";
    tc_help_begin("-- difficulty: easy normal hard\n", 32);
    tc_run(&reader);
    now = 1000; tc_advance(now);
    open_settings();
    tap(TC_BTN_RIGHT);
    close_menu();
    for (int i = 0; i < 60; i++) tap(0);
    CHECK_EQ(tc_difficulty_next_game(), 0);
    CHECK_EQ(stored("diffnext:rd"), -1);
}

static void test_hints_row(void) {
    start("", "hintsrow");
    CHECK_EQ(tc_hints_enabled(), 1);
    open_settings();
    for (int i = 0; i < 6; i++) tap(TC_BTN_DOWN);
    uint32_t on = screen_hash();
    tap(TC_BTN_A);
    CHECK_EQ(tc_hints_enabled(), 0);
    CHECK_EQ(stored("hints"), 0);
    CHECK(screen_hash() != on);
    tap(TC_BTN_RIGHT);
    CHECK_EQ(tc_hints_enabled(), 1);
    CHECK_EQ(stored("hints"), 1);
    CHECK_EQ(screen_hash(), on);
    close_menu();
}

void test_settings(void) {
    test_mixer_classes();
    test_levels_stored();
    test_difficulty_declared();
    test_difficulty_menu();
    test_menu_rows();
    test_difficulty_unused();
    test_difficulty_next_game();
    test_language_and_about();
    test_hints_row();
}
