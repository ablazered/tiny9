/* Tests of the C shell, the launcher for boards whose Lua heap is too small for the Lua launcher. */
#include "shell_c_host.h"
#include "aot.h"
#include "modem_rx.h"

static uint8_t *received;
static uint32_t received_len;
void __real_tc_modem_status(tc_modem_st *st);
int __real_tc_modem_result(const uint8_t **p, uint32_t *len);
void __wrap_tc_modem_status(tc_modem_st *st) { __real_tc_modem_status(st); if (received) st->state = TC_MODEM_DONE; }
int __wrap_tc_modem_result(const uint8_t **p, uint32_t *len) {
    if (!received) return __real_tc_modem_result(p, len);
    *p = received; *len = received_len;
    return 0;
}
int tc_host_aot_chip(void) { return TC_AOT_CHIP_ESP32S3; }

int test_failures;
#ifdef TC_ARENA_HOST
static void *block;
void *tc_host_arena(size_t need) { free(block); block = aligned_alloc(16, (need + 15) & ~(size_t)15); return block; }
#endif

static void test_kind(void) {
    tc_shell_force(-1);
    CHECK_EQ(tc_board_set(tc_catalog_find("esp32s3-ls027b7dh01-400x240")), 0);
    CHECK_EQ(tc_shell_kind(), TC_SHELL_LUA);
    CHECK_EQ(tc_board_set(tc_catalog_find("esp32c3-st7567-128x64")), 0);
    CHECK_EQ(tc_shell_kind(), TC_SHELL_C);
    tc_shell_force(TC_SHELL_LUA);
    CHECK_EQ(tc_shell_kind(), TC_SHELL_LUA);
    tc_shell_force(-1);
    CHECK_EQ(tc_board_set(tc_catalog_find("esp32s3-ls027b7dh01-400x240")), 0);
    tc_shell_force(TC_SHELL_C);
    CHECK_EQ(tc_shell_kind(), TC_SHELL_C);
    tc_shell_force(-1);
}

/* Save format shared with the Lua launcher: magic u16, last, shelf, program per extension, file becoming a game, games seen, launches. */
static void check_save(const char *last, const char *shelf, const char *ext, const char *id) {
    int i = slot_for(0);
    CHECK(i >= 0);
    if (i < 0) return;
    const uint8_t *p = slots[i].img;
    CHECK(p[0] == 0x45 && p[1] == 0x4C);
    CHECK(p[2] == strlen(last) && !memcmp(p + 3, last, p[2]));
    p += 3 + p[2];
    CHECK(p[0] == strlen(shelf) && !memcmp(p + 1, shelf, p[0]));
    p += 1 + p[0];
    const int openers = *p++;
    CHECK(openers == (ext != NULL));
    for (int k = 0; k < openers; k++) {
        CHECK(p[0] == strlen(ext) && !memcmp(p + 1, ext, p[0]));
        p += 1 + p[0];
        CHECK(p[0] == strlen(id) && !memcmp(p + 1, id, p[0]));
        p += 1 + p[0];
    }
    p += 1 + p[0];
    p += 1 + p[0];
    p++;
    const int seen = p[0] | p[1] << 8;
    CHECK(seen > 0);
    p += 2 + 2 * seen;
    CHECK(p[0] >= 1 && p[1] == strlen(last) && !memcmp(p + 2, last, p[1]));
}
static void menu_row(int slot) {
    CHECK(tc_menu_item_hook != NULL);
    if (tc_menu_item_hook) tc_menu_item_hook(slot, TC_BTN_A);
    frames(2);
}

static void test_flow(void) {
    boot(tb(TB_SMALL), TC_SHELL_C);
    CHECK(seen("Мои игры") && seen("Игры") && !seen("Недавние"));
    tap(TC_BTN_DOWN); tap(TC_BTN_RIGHT);
    CHECK(!seen("Мои игры") && strstr(drawn, "Alpha data"));
    tap(TC_BTN_A);
    CHECK(seen("Не подходит: ") && seen("Ключ: "));
    tap(TC_BTN_B); tap(TC_BTN_LEFT);
    tap(TC_BTN_DOWN); tap(TC_BTN_A); tap(TC_BTN_START);
    frames(2);
    leave_program("starter-lua");
    check_save("starter-lua", "s/", NULL, NULL);
    CHECK(strstr(drawn, "Starter"));
    tap(TC_BTN_B);
    to_top();
    CHECK(seen("Недавние") && seen("Мои игры"));
    tap(TC_BTN_A);
    long list = count_ink();
    tap(TC_BTN_SELECT);
    CHECK(count_ink() == list);
    tap(TC_BTN_X);
    CHECK(count_ink() > 0 && count_ink() != list);
    taps(TC_BTN_DOWN, 2); tap(TC_BTN_B);
    CHECK(strstr(drawn, "Starter"));
    tap(TC_BTN_X); tap(TC_BTN_X); tap(TC_BTN_A);
    CHECK(seen("Тип: ") && !seen("A ещё раз: удалить") && find("starter-lua"));
    tap(TC_BTN_B);
}

static void test_delete(void) {
    boot(tb(TB_SMALL), TC_SHELL_C);
    to_top();
    CHECK(seen("Недавние"));
    tap(TC_BTN_DOWN);
    tap(TC_BTN_A); tap(TC_BTN_DOWN);
    tap(TC_BTN_X); tap(TC_BTN_A);
    CHECK(seen("A ещё раз: удалить") && find("d/cartprog/User data"));
    tap(TC_BTN_B);
    CHECK(!seen("A ещё раз: удалить"));
    tap(TC_BTN_A); tap(TC_BTN_A);
    CHECK(seen("Удалено") && !find("d/cartprog/User data"));
    tap(TC_BTN_A);
    CHECK(!strstr(drawn, "User data"));
    tap(TC_BTN_UP); tap(TC_BTN_X); tap(TC_BTN_X); tap(TC_BTN_A);
    CHECK(strstr(drawn, "(1)") != NULL);
    tap(TC_BTN_A);
    CHECK(!find("p/mine") && find("d/mine/Mine data"));
    tap(TC_BTN_B);
}

static void test_space(void) {
    boot(tb(TB_SMALL), TC_SHELL_C);
    to_top();
    menu_row(2);
    CHECK(seen("Память") && seen("Занято: ") && seen(", свободно: "));
    CHECK(seen("Занято: ") && !seen("Своих игр нет"));
    int rows = 0, big = -1;
    for (int i = 0; i < 24; i++) {
        if (!files[i].used || files[i].builtin) continue;
        rows++;
        if (big < 0 || files[i].len > files[big].len || (files[i].len == files[big].len && strcmp(files[i].key, files[big].key) < 0)) big = i;
    }
    char key[TC_STORE_KEY_MAX + 1];
    snprintf(key, sizeof key, "%s", files[big].key);
    CHECK(rows > 1);
    file_t backup = files[big];
    backup.data = malloc(backup.len);
    memcpy(backup.data, files[big].data, backup.len);
    tap(TC_BTN_A);
    CHECK(seen("A ещё раз: удалить") && find(key));
    tap(TC_BTN_B);
    CHECK(!seen("A ещё раз: удалить") && find(key));
    tap(TC_BTN_A); tap(TC_BTN_A);
    CHECK(seen("Удалено") && !find(key));
    tap(TC_BTN_A);
    CHECK(seen("Память") && seen("Занято: "));
    int left = 0;
    for (int i = 0; i < 24; i++) left += files[i].used && !files[i].builtin;
    CHECK(left == rows - 1);
    for (int i = 0; i < 24; i++) if (!files[i].used) { files[i] = backup; break; }
    tap(TC_BTN_B);
    CHECK(seen("Игры"));
    menu_row(3);
    CHECK(seen("Версия Tiny9: "));
    tap(TC_BTN_B);
    CHECK(seen("Игры"));
}

static char file_opened[64];
void tc_host_file_open(const char *program_id) {
    snprintf(file_opened, sizeof file_opened, "%s", program_id ? program_id : "-");
    if (program_id) add("d/cartprog/User data", "build/shell/data_user.t9", 0);
}
static void restart(void) { tc_store_scan(); boot(tb(TB_LCD), TC_SHELL_C); }
static void swap_cart(const char *key, const char *path) {
    const int builtin = find(key)->builtin;
    free(find(key)->data);
    find(key)->used = 0;
    add(key, path, builtin);
}
static void remove_cart(const char *key) { free(find(key)->data); find(key)->used = 0; }
static void test_new_games(void) {
    boot(tb(TB_LCD), TC_SHELL_C);
    tc_set_lang(TC_LANG_RU);
    add("longest", "build/shell/long.t9", TC_STORE_BUILTIN);
    add("two-game", "build/launch/ab_two.t9", TC_STORE_WITH_IMAGE);
    restart();
    CHECK(!seen("Запустить сейчас?") && !seen("Игра установлена."));
    swap_cart("longest", "build/launch/ab_one.t9");
    restart();
    CHECK(!seen("Запустить сейчас?"));
    remove_cart("longest");
    remove_cart("two-game");
    add("p/mine2", "build/shell/mine.t9", 0);
    restart();
    CHECK(seen("Игра установлена.") && seen("Запустить сейчас?") && strstr(drawn, "Mine"));
    tap(TC_BTN_B);
    CHECK(!seen("Запустить сейчас?") && seen("Мои игры") && strstr(drawn, "Mine"));
    restart();
    CHECK(!seen("Запустить сейчас?"));
    swap_cart("p/mine2", "build/shell/long.t9");
    restart();
    CHECK(seen("Запустить сейчас?") && strstr(drawn, "A program name"));
    tap(TC_BTN_B);
    swap_cart("p/mine2", "build/shell/mine.t9");
    add("d/cartprog/User data 2", "build/shell/data_user2.t9", 0);
    const int data_last = find("d/cartprog/User data 2") > find("p/mine2");
    restart();
    CHECK(!seen("Запустить сейчас?") && seen("Мои игры") && strstr(drawn, "User data 2") && strstr(drawn, "Mine"));
    tap(TC_BTN_A);
    frames(2);
    leave_program(data_last ? "cartprog/User data 2" : "mine");
    CHECK(!seen("Запустить сейчас?"));
    remove_cart("p/mine2");
    remove_cart("d/cartprog/User data 2");
    restart();
    add("p/mine2", "build/shell/mine.t9", 0);
    add("d/cartprog/User data 2", "build/shell/data_user2.t9", 0);
    tc_store_scan();
    CHECK_EQ(tc_cart_launch(find("p/mine2")->data, find("p/mine2")->len), 0);
    frames(2);
    leave_program("mine");
    CHECK(!seen("Запустить сейчас?") && seen("Мои игры"));
    tap(TC_BTN_A);
    frames(2);
    leave_program("mine");
    tc_set_lang(TC_LANG_EN);
}

static void test_open_file(void) {
    if (find("d/cartprog/User data")) tc_host_store_delete("d/cartprog/User data");
    boot(tb(TB_LCD), TC_SHELL_C);
    tc_set_lang(TC_LANG_RU);
    tc_file_offer("User data.TST", 5000);
    frames(2);
    CHECK(strstr(drawn, "Открыть User data.TST") && strstr(drawn, "Cart program") && strstr(drawn, "\n.tst\n"));
    tap(TC_BTN_A);
    CHECK(seen("Запустить сейчас?") && strstr(drawn, "Cart program"));
    tap(TC_BTN_B);
    CHECK(!strcmp(file_opened, "cartprog") && tc_file_name() == NULL);
    frames(70);
    CHECK(strstr(drawn, "User data") && seen("Мои игры") && !strcmp(tc_program_id(), "launcher"));
    tc_host_store_delete("d/cartprog/User data");
    tc_file_offer("User data.tst", 5000);
    frames(2);
    CHECK(seen("Запустить сейчас?"));
    tap(TC_BTN_SELECT);
    CHECK(strstr(drawn, "Открыть User data.tst"));
    tap(TC_BTN_A); tap(TC_BTN_A);
    frames(70);
    CHECK(!strcmp(tc_program_id(), "cartprog/User data"));
    leave_program("cartprog/User data");
    tc_file_offer("other.zzz", 5000);
    frames(2);
    CHECK(strstr(drawn, "Cart program") && !strstr(drawn, "\n.zzz\n"));
    tap(TC_BTN_B);
    CHECK(!strcmp(file_opened, "-") && tc_file_name() == NULL);
    check_save("d/cartprog/User data", "own", "tst", "cartprog");
}

static void rescan_shell(void) { boot(tb(TB_LCD), TC_SHELL_C); }
static void test_language_and_rx(void) {
    boot(tb(TB_LCD), TC_SHELL_C);
    tc_set_lang(TC_LANG_RU);
    frames(2);
    to_top();
    CHECK(strstr(drawn, "Другие") && strstr(drawn, "Добавить игру"));
    tc_set_lang(TC_LANG_EN);
    frames(2);
    CHECK(strstr(drawn, "Other") && strstr(drawn, "Add a game"));
    to_add(); tap(TC_BTN_A);
    CHECK(strstr(drawn, "Receive by sound") && !strstr(drawn, "Wi-Fi") && !strstr(drawn, "Choose a file"));
    tap(TC_BTN_A);
    CHECK(seen("поиск сигнала"));
    tap(TC_BTN_B);
    CHECK(strstr(drawn, "Receive by sound") && !seen("поиск сигнала"));
    taps(TC_BTN_B, 2);
    can_pick = can_wifi = 1;
    rescan_shell();
    to_add(); tap(TC_BTN_A);
    CHECK(strstr(drawn, "Receive over Wi-Fi") && strstr(drawn, "Choose a file"));
    tap(TC_BTN_A); frames(2);
    CHECK(wifi_opened == 1 && picked == 0);
    taps(TC_BTN_DOWN, 2); tap(TC_BTN_A);
    CHECK(wifi_opened == 1 && picked == 1);
    can_pick = can_wifi = 0;
    rescan_shell();
    tc_shell_rx_request();
    frames(2);
    CHECK(seen("поиск сигнала"));
    tap(TC_BTN_B);
}

static void test_rx_code_consent(void) {
    FILE *f = fopen("build/aot/cart_aot.t9", "rb");
    if (!f) { printf("cannot read build/aot/cart_aot.t9 (run tests/run.sh)\n"); exit(2); }
    received = malloc(1 << 20);
    received_len = (uint32_t)fread(received, 1, 1 << 20, f);
    fclose(f);
    boot(tb(TB_LCD), TC_SHELL_C);
    tc_set_lang(TC_LANG_EN);
    frames(2);
    to_top();
    to_add(); tap(TC_BTN_A); tap(TC_BTN_A);
    frames(2);
    CHECK(seen("Установить?"));
    store_puts = 0;
    tap(TC_BTN_A);
    CHECK(strstr(drawn, "Are you sure") && store_puts == 0);
    tap(TC_BTN_B);
    CHECK(store_puts == 0 && !strstr(drawn, "Are you sure"));
    taps(TC_BTN_B, 2);
    to_top();
    to_add(); tap(TC_BTN_A); tap(TC_BTN_A);
    frames(2);
    tap(TC_BTN_A);
    CHECK(strstr(drawn, "Are you sure"));
    tap(TC_BTN_A);
    CHECK_EQ(store_puts, 1);
    free(received);
    received = NULL;
    taps(TC_BTN_B, 3);
}

static void test_c3(void) {
    for (int i = 0; i < 8; i++) if (!strcmp(slots[i].id, "launcher")) slots[i].used = 0;
    add("p/mine", "build/shell/mine.t9", 0);
    tc_shell_force(-1);
    const tc_board *c3 = tc_catalog_find("esp32c3-st7567-128x64");
    CHECK_EQ(tc_board_set(c3), 0);
    CHECK_EQ(tc_run_shell(dummy_cart, sizeof dummy_cart), 0);
    frames(2);
    printf("  C3: the shell with %d carts in the store: no Lua heap, %zu bytes of catalog rows on the C heap (%zu a cart; the Lua launcher reads the same rows)\n", tc_store_scan(), sizeof(tc_store_entry) * (size_t)tc_store_scan(), sizeof(tc_store_entry));
    CHECK(!strcmp(tc_program_id(), "launcher") && tc_run_error() == NULL);
    CHECK_EQ(tc_lua_heap_used(), 0);
    to_top(); tap(TC_BTN_A);
    char list[sizeof drawn];
    memcpy(list, drawn, sizeof list);
    CHECK(tc_store_entry_at(0) != NULL);
    tap(TC_BTN_A);
    frames(2);
    CHECK(!strcmp(tc_program_id(), "mine") && tc_run_error() == NULL);
#ifdef TC_ARENA_HOST
    CHECK(tc_store_entry_at(0) == NULL);
#else
    CHECK(tc_store_entry_at(0) != NULL);
#endif
    printf("  C3 (heap %u KB): the small Lua game peaked at %u bytes of Lua heap\n", c3->heap / 1024, tc_lua_heap_peak());
    leave_program("mine");
    CHECK_EQ(tc_lua_heap_used(), 0);
    CHECK(tc_store_entry_at(0) != NULL);
    CHECK(!strcmp(list, drawn));
}

static int mark_of(int *at, int *of) {
    for (const char *p = drawn; *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : p + strlen(p))
        if (sscanf(p, "%d/%d", at, of) == 2) return 1;
    return 0;
}
static void walk(const tc_board *b) {
    boot(b, TC_SHELL_C);
    int help = 0, shown = 0, at = 0, of = 0;
    to_top();
    CHECK(seen("Игры") && mark_of(&at, &of));
    for (int s = 0; s < of; s++) {
        tap(TC_BTN_A);
        if (b->modem && s == of - 1) { tap(TC_BTN_A); shown |= seen("поиск сигнала") ? 8 : 0; tap(TC_BTN_DOWN); tap(TC_BTN_B); }
        for (int i = 0; i < 5 && !(b->modem && s == of - 1); i++) {
            long before = count_ink();
            tap(TC_BTN_X);
            help += count_ink() != before;
            tap(TC_BTN_DOWN); tap(TC_BTN_X); tap(TC_BTN_DOWN);
            shown |= seen("Тип: ") ? 1 : 0;
            tap(TC_BTN_A);
            int asked = seen("A ещё раз: удалить");
            shown |= asked ? 2 : 0;
            tap(TC_BTN_B);
            if (asked) tap(TC_BTN_B);
            tap(TC_BTN_DOWN);
        }
        tap(TC_BTN_B);
        tap(TC_BTN_DOWN);
    }
    CHECK(!strcmp(tc_program_id(), "launcher"));
    menu_row(1);
    CHECK(count_ink() > 0);
    tap(TC_BTN_DOWN); tap(TC_BTN_B);
    menu_row(3); tap(TC_BTN_DOWN);
    shown |= seen("Версия Tiny9: ") ? 4 : 0;
    menu_row(2);
    shown |= seen("Занято: ") && seen("Память") ? 16 : 0;
    tap(TC_BTN_A);
    shown |= seen("A ещё раз: удалить") ? 32 : 0;
    tap(TC_BTN_B); tap(TC_BTN_B);
    tap(TC_BTN_B);
    tc_file_offer("A file of the user with a long name.tst", 5000);
    frames(2);
    if (seen("выбрать") || seen("запустить")) {
        tap(TC_BTN_DOWN);
        if (!seen("запустить")) tap(TC_BTN_A);
        shown |= seen("запустить") ? 64 : 0;
        tap(TC_BTN_SELECT); tap(TC_BTN_B);
    } else shown |= tc_file_name() == NULL ? 64 : 0;
    if (bad) printf("  %dx%d: %d draw calls outside the screen, first: %s\n", b->w, b->h, bad, bad_what);
    CHECK_EQ(bad, 0);
    CHECK(help > 0 && shown == (b->modem ? 127 : 119));
    if (help == 0 || shown != (b->modem ? 127 : 119)) printf("  %dx%d: screens seen %d, help %d\n", b->w, b->h, shown, help);
    bad = 0;
}

static void sweep(void) {
    static const uint16_t sizes[][2] = { {96, 64}, {128, 64}, {128, 128}, {160, 128}, {160, 240}, {200, 96}, {200, 200}, {240, 240}, {250, 122}, {296, 128}, {320, 240}, {384, 168}, {400, 128}, {400, 240} };
    for (int l = 0; l < TC_LANGS; l++) {
        tc_set_lang(l);
        for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
            tc_board b = tb_240;
            b.w = sizes[i][0];
            b.h = sizes[i][1];
            walk(&b);
        }
        walk(tb(TB_SMALL));
        walk(tc_catalog_find("esp32c3-st7567-128x64"));
    }
    tc_set_lang(TC_LANG_EN);
}

int main(void) {
    add("cartprog", "build/launch/prog_wasm.t9", 1);
    add("starter-lua", "build/launch/prog_lua.t9", 1);
    add("d_alpha", "build/shell/data_alpha.t9", 1);
    add("d_beta", "build/shell/data_beta.t9", 1);
    add("p/mine", "build/shell/mine.t9", 0);
    add("d/cartprog/User data", "build/shell/data_user.t9", 0);
    add("d/mine/Mine data", "build/shell/data_mine.t9", 0);
    tc_set_scale(1);
    test_kind();
    test_flow();
    test_space();
    test_delete();
    test_language_and_rx();
    test_rx_code_consent();
    test_open_file();
    test_new_games();
    test_c3();
    add("longest", "build/shell/long.t9", 1);
    sweep();
    tb_select(tb_find("esp32s3-ls027b7dh01-400x240"));
    printf(test_failures ? "test_shell_c: %d FAILED\n" : "test_shell_c: all passed\n", test_failures);
    return test_failures != 0;
}
