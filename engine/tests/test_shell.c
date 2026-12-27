#include "boards.h"
#include <stdio.h>
#include <stdlib.h>
#include "run.h"
#include "store.h"
#include "arena.h"
#include "modem_rx.h"
#include "cover.h"
#include "test.h"
#include "lang_shell.inc"

int test_failures;

static int can_pick = 1, can_wifi = 1, can_hear = 1, picked, wifi_opened, heard;
int tc_host_can_pick_file(void) { return can_pick; }
void tc_host_pick_file(void) { picked++; }
int tc_host_can_receive(void) { return can_wifi; }
void tc_host_receive_open(void) { wifi_opened++; }
int tc_host_can_listen(void) { return can_hear; }
void tc_host_listen(void) { heard++; }

typedef struct { char key[TC_STORE_KEY_MAX + 1]; uint8_t *data; uint32_t len; int builtin, used; } file_t;
enum { FILES = 32 };
static file_t files[FILES];
static struct { char id[64]; uint8_t img[TC_SAVE_SIZE]; int used; } slots[8];
static uint8_t *shell_cart;
static uint32_t shell_len, clock_ms;

static uint8_t *slurp_file(const char *path, uint32_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { printf("cannot open %s (run tests/run.sh)\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    *len = (uint32_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(*len + 1);
    if (fread(b, 1, *len, f) != *len) exit(2);
    fclose(f);
    return b;
}

static void add(const char *key, const char *path, int builtin) {
    for (int i = 0; i < FILES; i++)
        if (!files[i].used) {
            snprintf(files[i].key, sizeof files[i].key, "%s", key);
            files[i].data = slurp_file(path, &files[i].len);
            files[i].builtin = builtin;
            files[i].used = 1;
            return;
        }
    exit(2);
}
static void add_bytes(const char *key, const uint8_t *buf, uint32_t len, int builtin) {
    for (int i = 0; i < FILES; i++)
        if (!files[i].used && !files[i].data) {
            snprintf(files[i].key, sizeof files[i].key, "%s", key);
            files[i].data = malloc(len);
            memcpy(files[i].data, buf, len);
            files[i].len = len;
            files[i].builtin = builtin;
            files[i].used = 1;
            return;
        }
    exit(2);
}
static file_t *find(const char *key) {
    for (int i = 0; i < FILES; i++) if (files[i].used && !strcmp(files[i].key, key)) return &files[i];
    return NULL;
}
static file_t *find_any(const char *key) {
    for (int i = 0; i < FILES; i++) if (files[i].data && !strcmp(files[i].key, key)) return &files[i];
    return NULL;
}

void tc_host_store_list(tc_store_item_fn item) {
    for (int i = 0; i < FILES; i++)
        if (files[i].used) item(files[i].key, files[i].builtin, files[i].data, files[i].data[10] | files[i].data[11] << 8, files[i].len);
}
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) {
    file_t *f = find(key);
    if (!f || f->len > cap) return -1;
    memcpy(buf, f->data, f->len);
    return (int32_t)f->len;
}
static char last_put[TC_STORE_KEY_MAX + 1];
static char file_opened[64];                       /* Program that received the waiting file from the launcher. "-" means that the file was dropped. */
static int file_answers;
static const char *install_as = "d/cartprog/User data";
void tc_host_file_open(const char *program_id) {
    snprintf(file_opened, sizeof file_opened, "%s", program_id ? program_id : "-");
    file_answers++;
    if (program_id) { file_t *f = find_any(install_as); if (f) f->used = 1; }
}
static int put_ok;
static void add_bytes(const char *key, const uint8_t *buf, uint32_t len, int builtin);
int tc_host_store_put(const char *key, const uint8_t *buf, uint32_t len) {
    snprintf(last_put, sizeof last_put, "%s", key);
    if (!put_ok) return -1;
    add_bytes(key, buf, len, 0);
    return 0;
}
int tc_host_store_delete(const char *key) {
    file_t *f = find(key);
    if (!f || f->builtin == TC_STORE_BUILTIN) return -1;
    free(f->data);
    f->data = NULL;
    f->used = 0;
    return 0;
}
uint32_t tc_host_store_free(void) { return 123456; }
static int st_on;
static char st_deleted[TC_STORE_KEY_MAX + 1];
static int st_with_saves = -1;
static const tc_storage_volume st_vols[] = { { "user files", 5000000u, 1200000u }, { "saves", 1048576u, 3000u } };
static const tc_storage_item st_items[] = { { "u/big.gb", "big", "gameboy", "p/gameboy/big", 1048576u, TC_ST_DATA, 1 }, { "p/gameboy/big", "gameboy/big", "gameboy", "", 3000u, TC_ST_SAVES, 1 },
    { "gameboy", "gameboy", "gameboy", "", 45429u, TC_ST_BUILTIN, 0 } };
int tc_host_storage_scan(void) { return st_on ? 3 : 0; }
int tc_host_storage_volumes(void) { return st_on ? 2 : 0; }
void tc_host_storage_item(int i, tc_storage_item *out) { *out = i >= 0 && i < 3 ? st_items[i] : (tc_storage_item){ "", "", "", "", 0, TC_ST_FILE, 0 }; }
void tc_host_storage_volume(int v, tc_storage_volume *out) { *out = v >= 0 && v < 2 ? st_vols[v] : (tc_storage_volume){ "", 0, 0 }; }
int tc_host_storage_delete(const char *key, int with_saves) { snprintf(st_deleted, sizeof st_deleted, "%s", key); st_with_saves = with_saves; return 0; }

static int slot_for(int create) {
    for (int i = 0; i < 8; i++) if (slots[i].used && !strcmp(slots[i].id, tc_program_id())) return i;
    for (int i = 0; create && i < 8; i++)
        if (!slots[i].used) { slots[i].used = 1; snprintf(slots[i].id, sizeof slots[i].id, "%s", tc_program_id()); return i; }
    return -1;
}
void tc_host_save_load(uint8_t *buf, int len) {
    int i = slot_for(0);
    if (i < 0) memset(buf, 0, (size_t)len); else memcpy(buf, slots[i].img, (size_t)len);
}
void tc_host_save_store(const uint8_t *buf, int len) {
    int i = slot_for(1);
    CHECK(i >= 0);
    if (i >= 0) memcpy(slots[i].img, buf, (size_t)len);
}
void tc_host_exit_to_shell(void) { CHECK_EQ(tc_run_shell(shell_cart, shell_len), 0); }


void *tc_host_screen(size_t need) {
    static void *p;
    static size_t cap;
    if (need > cap) { free(p); p = calloc(1, need); cap = p ? need : 0; }
    return p;
}
static void frames(int n) { while (n-- > 0) tc_advance(clock_ms += 34); }
static void tap(uint32_t mask) { tc_set_buttons(mask); frames(1); tc_set_buttons(0); frames(1); }

typedef struct {
    uint8_t shelves, items, col, orphans; int32_t bad_launch, engine, free_bytes;
    char mode[24], shelf[72], name[72], last[104], shelf_key[104]; uint8_t unfit; char why[100]; uint16_t width, height; uint8_t bad; char bad_what[160]; char names[400]; uint8_t deps; char modes[200];
} probe_t;

static const uint8_t *pstr(const uint8_t *p, char *out, size_t cap) {
    size_t n = *p++;
    if (n >= cap) n = cap - 1;
    memcpy(out, p, n);
    out[n] = 0;
    return p + n;
}

static probe_t probe(void) {
    uint8_t raw[1400];
    probe_t r;
    memset(&r, 0, sizeof r);
    tc_save_get(2048, raw, sizeof raw);
    r.shelves = raw[0]; r.items = raw[1]; r.col = raw[2]; r.orphans = raw[3];
    memcpy(&r.bad_launch, raw + 4, 4); memcpy(&r.engine, raw + 8, 4); memcpy(&r.free_bytes, raw + 12, 4);
    const uint8_t *p = pstr(raw + 16, r.mode, sizeof r.mode);
    p = pstr(p, r.shelf, sizeof r.shelf);
    p = pstr(p, r.name, sizeof r.name);
    p = pstr(p, r.last, sizeof r.last);
    p = pstr(p, r.shelf_key, sizeof r.shelf_key);
    r.unfit = *p++;
    p = pstr(p, r.why, sizeof r.why);
    r.width = (uint16_t)(p[0] | p[1] << 8);
    r.height = (uint16_t)(p[2] | p[3] << 8);
    r.bad = p[4];
    p = pstr(p + 5, r.bad_what, sizeof r.bad_what);
    size_t n = (size_t)(p[0] | p[1] << 8);
    if (n >= sizeof r.names) n = sizeof r.names - 1;
    memcpy(r.names, p + 2, n);
    r.names[n] = 0;
    r.deps = p[2 + n];
    pstr(p + 3 + n, r.modes, sizeof r.modes);
    return r;
}

static void test_storage_api(void) {
    uint8_t raw[400];
    int32_t n, vols, total, used, bytes, deletable, del;
    char vname[32], key0[32], kind0[16], saves1[32], prog2[32], key5[8];
    uint32_t cn;
    st_on = 1;
    uint8_t *shell = slurp_file("build/launch/shell_storage.t9", &cn);
    CHECK_EQ(tc_run_shell(shell, cn), 0);
    frames(2);
    tc_save_get(0, raw, sizeof raw);
    free(shell);
    memcpy(&n, raw, 4); memcpy(&vols, raw + 4, 4);
    const uint8_t *p = pstr(raw + 8, vname, sizeof vname);
    p = pstr(p, key0, sizeof key0);
    memcpy(&total, p, 4); memcpy(&used, p + 4, 4); memcpy(&bytes, p + 8, 4);
    p = pstr(p + 12, kind0, sizeof kind0);
    p = pstr(p, saves1, sizeof saves1);
    p = pstr(p, prog2, sizeof prog2);
    memcpy(&deletable, p, 4); memcpy(&del, p + 4, 4);
    pstr(p + 8, key5, sizeof key5);
    CHECK_EQ(n, 3); CHECK_EQ(vols, 2);
    CHECK(!strcmp(vname, "user files") && !strcmp(key0, "u/big.gb") && !strcmp(kind0, "data") && !strcmp(saves1, "") && !strcmp(prog2, "gameboy") && !key5[0]);
    CHECK_EQ(total, 5000000); CHECK_EQ(used, 1200000); CHECK_EQ(bytes, 1048576); CHECK_EQ(deletable, 1); CHECK_EQ(del, 0);
    CHECK(!strcmp(st_deleted, "u/probe") && st_with_saves == 1);
    st_on = 0;
}

static void expect_state(const char *mode, const char *shelf, const char *name) {
    probe_t p = probe();
    int ok = !strcmp(p.mode, mode) && !strcmp(p.shelf, shelf) && !strcmp(p.name, name);
    CHECK(ok);
    if (!ok) printf("  state is %s / '%s' / '%s', wanted %s / '%s' / '%s'\n", p.mode, p.shelf, p.name, mode, shelf, name);
}
static void expect_shelves(const char *names) {
    probe_t p = probe();
    CHECK(!strcmp(p.names, names));
    if (strcmp(p.names, names)) printf("  shelves are %s, wanted %s\n", p.names, names);
}

/* Larger Lua heap and pool than TB_SMALL: the launcher's Lua heap on a 64-bit host is about 1.6 times as large as on the device. */
static const tc_board *launcher_small(void) {
    static tc_board b;
    b = *tb(TB_SMALL);
    b.heap = 288u << 10;
    b.pool = 128u << 10;
    return &b;
}

static void boot_shell(const char *path) {
    shell_cart = slurp_file(path, &shell_len);
    int r = tc_run_shell(shell_cart, shell_len);
    CHECK_EQ(r, 0);
    if (r) printf("  %s: %s\n", path, tc_run_error() ? tc_run_error() : "?");
    CHECK(tc_run_error() == NULL);
    frames(2);
}

static void leave_program(const char *id) {
    CHECK(!strcmp(tc_program_id(), id));
    CHECK(tc_run_error() == NULL);
    tc_request_exit();
    frames(2);
    CHECK(!strcmp(tc_program_id(), "launcher"));
}

static void to_shelf(const char *name) {
    tap(TC_BTN_LEFT);
    for (int i = 0; i < 20; i++) tap(TC_BTN_UP);
    for (int i = 0; i < 20 && strcmp(probe().shelf, name); i++) tap(TC_BTN_DOWN);
    CHECK(!strcmp(probe().shelf, name));
}
static void to_item(const char *shelf, const char *name) {
    to_shelf(shelf);
    tap(TC_BTN_RIGHT);
    for (int i = 0; i < 20; i++) tap(TC_BTN_UP);
    for (int i = 0; i < 20 && strcmp(probe().name, name); i++) tap(TC_BTN_DOWN);
    expect_state("games", shelf, name);
}
/* System menu rows: 1 Shortcuts (only on a board with a MENU button), 2 Storage, 3 About this console. */
static void menu_row(int slot) {
    CHECK(tc_menu_item_hook != NULL);
    if (tc_menu_item_hook) tc_menu_item_hook(slot, TC_BTN_A);
    frames(2);
}

static void test_shelves_and_launch(void) {
    probe_t p = probe();
    expect_shelves("My games=2|Cart program=3|Other=1|Add a game=3");
    CHECK_EQ(p.bad_launch, -1);
    CHECK_EQ(p.engine, TC_ENGINE_VERSION);
    CHECK_EQ(p.free_bytes, 123456);
    expect_state("groups", "My games", "Mine");
    to_item("Cart program", "Alpha data");
    tap(TC_BTN_A);
    frames(2);
    CHECK(!strcmp(tc_program_id(), "cartprog/Alpha data"));
    CHECK(tc_run_error() == NULL);
    char got[8] = {0};
    tc_save_get(0, got, 6);
    CHECK(!strcmp(got, "Dalpha"));
    leave_program("cartprog/Alpha data");
    frames(2);
    expect_shelves("Recent=1|My games=2|Cart program=3|Other=1|Add a game=3");
    expect_state("games", "Cart program", "Alpha data");
    p = probe();
    CHECK_EQ(p.col, 1);
    CHECK(!strcmp(p.last, "d_alpha"));
    CHECK(!strcmp(p.shelf_key, "p/cartprog"));
}

static void test_columns_and_plain_launch(void) {
    tap(TC_BTN_DOWN);
    tap(TC_BTN_DOWN);
    expect_state("games", "Cart program", "User data");
    tap(TC_BTN_DOWN);
    expect_state("games", "Cart program", "Alpha data");
    tap(TC_BTN_UP);
    expect_state("games", "Cart program", "User data");
    tc_set_buttons(TC_BTN_UP);
    frames(120);
    expect_state("games", "Cart program", "Alpha data");
    tc_set_buttons(0);
    frames(2);
    tap(TC_BTN_UP);
    tap(TC_BTN_UP);
    tap(TC_BTN_SELECT);
    expect_state("games", "Cart program", "Beta data");
    tap(TC_BTN_B);
    expect_state("groups", "Cart program", "Beta data");
    tap(TC_BTN_RIGHT);
    expect_state("games", "Cart program", "Beta data");
    tap(TC_BTN_LEFT);
    tap(TC_BTN_A);
    expect_state("games", "Cart program", "Beta data");
    to_item("Other", "Starter");
    tap(TC_BTN_START);
    frames(2);
    CHECK(!strcmp(tc_program_id(), "starter-lua"));
    leave_program("starter-lua");
    expect_state("games", "Other", "Starter");
    CHECK(!strcmp(probe().last, "starter-lua"));
    CHECK(!strcmp(probe().shelf_key, "s/"));
    expect_shelves("Recent=2|My games=2|Cart program=3|Other=1|Add a game=3");
}

static void test_delete(void) {
    file_t *mine = find("p/mine");
    mine->used = 0;
    tc_store_scan();
    boot_shell("build/shell/launcher_probe.t9");
    probe_t p = probe();
    CHECK_EQ(p.orphans, 1);
    expect_shelves("Recent=2|My games=1|Cart program=3|Other=1|Add a game=3");
    to_item("My games", "User data");
    tap(TC_BTN_X);
    expect_state("info", "My games", "User data");
    tap(TC_BTN_A);
    tap(TC_BTN_B);
    tap(TC_BTN_A);
    CHECK(find("d/cartprog/User data") != NULL);
    tap(TC_BTN_A);
    CHECK(find("d/cartprog/User data") == NULL);
    tap(TC_BTN_A);
    CHECK(!strcmp(probe().mode, "games"));
    expect_shelves("Recent=2|Cart program=2|Other=1|Add a game=3");
    to_item("Other", "Starter");
    tap(TC_BTN_X);
    expect_state("help", "Other", "Starter");
    tap(TC_BTN_X);
    expect_state("info", "Other", "Starter");
    tap(TC_BTN_A);
    CHECK(find("starter-lua") != NULL);
    tap(TC_BTN_A);
    expect_state("games", "Other", "Starter");
    menu_row(3);
    expect_state("console", "Other", "Starter");
    tap(TC_BTN_B);
    expect_state("games", "Other", "Starter");
}

static void test_with_image(void) {
    add("two-game", "build/launch/ab_two.t9", TC_STORE_WITH_IMAGE);
    tc_store_scan();
    boot_shell("build/shell/launcher_probe.t9");
    CHECK(strcmp(probe().mode, "arrived") != 0);
    expect_shelves("Recent=2|Arduboy=1|Cart program=2|Other=1|Add a game=3");
    to_shelf("Arduboy");
    tap(TC_BTN_RIGHT);
    tap(TC_BTN_X);
    if (!strcmp(probe().mode, "help")) tap(TC_BTN_X);
    CHECK(!strcmp(probe().mode, "info"));
    tap(TC_BTN_A);
    tap(TC_BTN_A);
    CHECK(find("two-game") == NULL);
    tap(TC_BTN_A);
    expect_shelves("Recent=2|Cart program=2|Other=1|Add a game=3");
}

static void test_other_programs(void) {
    static const char *const hidden =
        "function _init() for n in string.gmatch('sys_count sys_text sys_num sys_launch sys_delete sys_free sys_file sys_file_open sys_st_scan sys_st_text sys_st_num sys_st_volumes sys_st_vol_name sys_st_vol_num sys_st_delete sys_engine sys_fit sys_help sys_cover sys_lang sys_tr sys_rx_begin sys_rx_install SYS_KEY SYS_SHELF', '%S+') do "
        "if _G[n] ~= nil then error('visible: ' .. n) end end end function _update() end function _draw() end";
    CHECK_EQ(tc_run_lua(hidden, (uint32_t)strlen(hidden)), 0);
    CHECK(tc_run_error() == NULL);
    static const char *const call = "function _init() sys_count() end function _update() end function _draw() end";
    CHECK_EQ(tc_run_lua(call, (uint32_t)strlen(call)), 0);
    CHECK(tc_run_error() == NULL);
    uint32_t n;
    uint8_t *plain = slurp_file("build/launch/prog_lua.t9", &n);
    CHECK_EQ(tc_run_shell(plain, n), TC_LAUNCH_NOT_A_PROGRAM);
    uint8_t *data = slurp_file("build/launch/data_ok.t9", &n);
    CHECK_EQ(tc_run_shell(data, n), TC_LAUNCH_NOT_A_PROGRAM);
    CHECK_EQ(tc_run_shell((const uint8_t *)"not a cart", 10), TC_LAUNCH_BAD_CART);
    free(plain);
    free(data);
}

static void test_add_ways(void) {
    to_item("Add a game", "Choose a file");
    tap(TC_BTN_A);
    CHECK(picked == 1 && !wifi_opened && !heard);
    expect_state("games", "Add a game", "Choose a file");
    to_item("Add a game", "Receive over Wi-Fi");
    tap(TC_BTN_A);
    frames(2);
    CHECK(wifi_opened == 1 && picked == 1);
    to_item("Add a game", "Receive by sound");
    tap(TC_BTN_A);
    CHECK(heard == 1);
    expect_state("rx", "Add a game", "Receive by sound");
    tap(TC_BTN_B);
    can_pick = can_wifi = 0;
    boot_shell("build/shell/launcher_probe.t9");
    CHECK(strstr(probe().names, "|Add a game=1") != NULL);
    can_hear = 0;
    boot_shell("build/shell/launcher_probe.t9");
    CHECK(strstr(probe().names, "Add a game") == NULL);
    can_pick = can_wifi = can_hear = 1;
    boot_shell("build/shell/launcher_probe.t9");
}

static void test_receive(void) {
    FILE *probe_f = fopen("build/modem/rx/F_clean48.s16", "rb");
    if (!probe_f) {
        printf("SKIP test_receive: no modem signals in build/modem/rx (tests/run.sh makes them when the modem reference is present)\n");
        return;
    }
    fclose(probe_f);
    uint32_t n;
    uint8_t *raw = slurp_file("build/modem/rx/F_clean48.s16", &n);
    const int16_t *s = (const int16_t *)raw;
    n /= 2;
    to_item("Add a game", "Receive by sound");
    tap(TC_BTN_A);
    expect_state("rx", "Add a game", "Receive by sound");
    CHECK(tc_shell_rx_active());
    tap(TC_BTN_B);
    expect_state("games", "Add a game", "Receive by sound");
    CHECK(!tc_shell_rx_active());
    to_item("Other", "Starter");
    tc_shell_rx_request();
    frames(2);
    expect_state("rx", "Other", "Starter");
    uint32_t at = 0;
    while (at < n && tc_shell_rx_push48(s + at, (int)(n - at < 4800 ? n - at : 4800))) {
        at += 4800;
        frames(1);
    }
    CHECK(at < n);
    frames(2);
    tap(TC_BTN_B);
    CHECK(last_put[0] == 0);
    expect_state("games", "Other", "Starter");
    CHECK(!tc_shell_rx_active());
    tc_shell_rx_request();
    frames(2);
    for (at = 0; at < n && tc_shell_rx_push48(s + at, (int)(n - at < 4800 ? n - at : 4800)); at += 4800) frames(1);
    frames(2);
    CHECK(last_put[0] == 0);
    tap(TC_BTN_A);
    CHECK(!strcmp(last_put, "p/modem-e2e"));
    tap(TC_BTN_A);
    expect_state("games", "Other", "Starter");
    CHECK(!tc_shell_rx_active());
    put_ok = 1;
    last_put[0] = 0;
    tc_shell_rx_request();
    frames(2);
    for (at = 0; at < n && tc_shell_rx_push48(s + at, (int)(n - at < 4800 ? n - at : 4800)); at += 4800) frames(1);
    frames(2);
    tap(TC_BTN_A);
    CHECK(!strcmp(last_put, "p/modem-e2e"));
    tap(TC_BTN_A);
    CHECK(!strcmp(probe().mode, "arrived") && probe().items == 1);
    tap(TC_BTN_B);
    CHECK(!strcmp(probe().mode, "games") && !strcmp(probe().name, "Modem e2e"));
    put_ok = 0;
    file_t *e2e = find("p/modem-e2e");
    if (e2e) { free(e2e->data); e2e->data = NULL; e2e->used = 0; }
    tc_store_scan();
    boot_shell("build/shell/launcher_probe.t9");
    free(raw);
}

static void test_receive_lease(void) {
    uint32_t n;
    uint8_t *cart = slurp_file("build/launch/prog_wasm.t9", &n);
    tc_shell_rx_request();
    frames(2);
    CHECK(tc_shell_rx_active());
    CHECK_EQ(tc_cart_launch(cart, n), 0);
    CHECK(!tc_shell_rx_active());
    tc_shell_rx_request();
    CHECK(!tc_shell_rx_active());
    tc_modem_st st;
    tc_modem_status(&st);
    CHECK_EQ(st.samples, 0);
    leave_program("cartprog");
    frames(2);
    CHECK(!strcmp(tc_program_id(), "launcher"));
    tc_shell_rx_request();
    CHECK(tc_shell_rx_active());
    frames(2);
    tap(TC_BTN_B);
    CHECK(!tc_shell_rx_active());
    free(cart);
}

static void test_shelf_names(void) {
    add("two-game", "build/launch/ab_two.t9", 1);
    add("ab-one", "build/launch/ab_one.t9", 1);
    add("ai-one", "build/launch/ai_one.t9", 1);
    tc_store_scan();
    boot_shell("build/shell/launcher_probe.t9");
    CHECK(!strcmp(probe().mode, "groups") || !strcmp(probe().mode, "games"));
    expect_shelves("Recent=3|Arduboy=1|Cart program=2|Other=3|Add a game=3");
    for (int i = 0; i < FILES; i++)
        if (files[i].used && (!strcmp(files[i].key, "two-game") || !strcmp(files[i].key, "ab-one") || !strcmp(files[i].key, "ai-one"))) { free(files[i].data); files[i].used = 0; }
    tc_store_scan();
    boot_shell("build/shell/launcher_probe.t9");
}

static void test_unfit(void) {
    CHECK_EQ(probe().unfit, 0);
    CHECK_EQ(tc_board_set(launcher_small()), 0);
    boot_shell("build/shell/launcher_probe.t9");
    probe_t p = probe();
    CHECK(p.unfit >= 2);
    CHECK_EQ(tb_select(tb_find("esp32s3-ls027b7dh01-400x240")), 0);
    boot_shell("build/shell/launcher_probe.t9");
    CHECK_EQ(probe().unfit, 0);
}

static void back_to_tiles(void) {
    for (int i = 0; i < 4 && strcmp(probe().mode, "games") && strcmp(probe().mode, "groups"); i++) tap(TC_BTN_B);
}
static void visit_tile(void) {
    probe_t p = probe();
    if (!strcmp(p.shelf, tc_sys_tr("Добавить игру"))) {
        tap(TC_BTN_A);
        if (!strcmp(probe().mode, "rx")) tap(TC_BTN_DOWN);
    } else {
        tap(TC_BTN_X);
        tap(TC_BTN_DOWN);
        tap(TC_BTN_X);
        tap(TC_BTN_DOWN);
        tap(TC_BTN_A);
    }
    back_to_tiles();
    if (strcmp(probe().mode, "games")) tap(TC_BTN_RIGHT);
    CHECK(!strcmp(probe().mode, "games"));
    if (strcmp(probe().mode, "games")) printf("  after the screens of '%s' / '%s': %s\n", p.shelf, p.name, probe().mode);
}
static void walk_screens(const tc_board *b) {
    CHECK_EQ(tc_board_set(b), 0);
    boot_shell("build/shell/launcher_probe.t9");
    frames(2);
    probe_t p = probe();
    if (tc_run_error() || strcmp(tc_program_id(), "launcher")) return;
    int k = tc_phys_w() / 400 < (tc_phys_h() - 12) / 228 ? tc_phys_w() / 400 : (tc_phys_h() - 12) / 228;
    if (k < 1) k = 1;
    CHECK_EQ(p.width, tc_phys_w() / k);
    CHECK(p.height <= tc_phys_h() / k && p.height >= (tc_phys_h() - 12) / k);  /* the hint zone takes 12 rows when the display is tall enough */
    tap(TC_BTN_LEFT);
    for (int s = 0; s < p.shelves; s++) tap(TC_BTN_UP);
    for (int s = 0; s < p.shelves; s++) {
        CHECK(!strcmp(probe().mode, "groups"));
        tap(TC_BTN_RIGHT);
        for (int k = 0; k < 64 && probe().col > 1; k++) tap(TC_BTN_UP);
        int n = probe().items;
        for (int i = 1; i <= n; i++) {
            CHECK_EQ(probe().col, i);
            if (i <= 3 || i == n) visit_tile();
            tap(TC_BTN_DOWN);
        }
        tap(TC_BTN_B);
        tap(TC_BTN_DOWN);
    }
    menu_row(1);
    tap(TC_BTN_DOWN);
    tap(TC_BTN_B);
    menu_row(2);
    tap(TC_BTN_DOWN);
    tap(TC_BTN_A);
    tap(TC_BTN_B);
    tap(TC_BTN_B);
    menu_row(3);
    tap(TC_BTN_DOWN);
    tap(TC_BTN_B);
    p = probe();
    if (p.bad) printf("  %dx%d: %d draw calls outside the screen, first: %s\n", b->w, b->h, p.bad, p.bad_what);
    CHECK_EQ(p.bad, 0);
    CHECK(!strcmp(p.mode, "groups"));
    char want[80];
    snprintf(want, sizeof want, "console games groups help info%s%s space", b->modem ? " rx" : "", b->has_menu_button ? " shortcuts" : "");
    CHECK(!strcmp(p.modes, want));
    if (strcmp(p.modes, want)) printf("  %dx%d: screens seen: %s\n", b->w, b->h, p.modes);
    tc_file_offer("A file of the user with a long name.op", 5000);
    frames(2);
    if (strcmp(probe().mode, "open")) {                 /* A board that runs no WASM program has no program for a file and refuses the file at once. */
        CHECK(tc_file_name() == NULL && probe().unfit >= 7);
        return;
    }
    tap(TC_BTN_DOWN);
    tap(TC_BTN_RIGHT);
    tap(TC_BTN_UP);
    tap(TC_BTN_LEFT);
    tap(TC_BTN_UP);
    tap(TC_BTN_A);
    tap(TC_BTN_DOWN);
    tap(TC_BTN_A);
    CHECK(!strcmp(probe().mode, "open_ask"));
    tap(TC_BTN_SELECT);
    tap(TC_BTN_B);
    tap(TC_BTN_B);
    p = probe();
    if (p.bad) printf("  %dx%d: %d draw calls outside the screen on Where to open, first: %s\n", b->w, b->h, p.bad, p.bad_what);
    CHECK_EQ(p.bad, 0);
    CHECK(!strcmp(p.modes, "games open open_ask"));
    if (strcmp(p.modes, "games open open_ask")) printf("  %dx%d: screens seen: %s\n", b->w, b->h, p.modes);
    tc_file_offer("noext", 5000);
    frames(2);
    tap(TC_BTN_DOWN);
    CHECK_EQ(probe().bad, 0);
    tap(TC_BTN_B);
    CHECK(!strcmp(probe().mode, "games") && tc_file_name() == NULL);
    file_t *a = find("cov-tiny"), *z = find("cov-blocks");
    for (int round = 0; round < 2; round++) {
        a->used = round == 0 ? 0 : 1;
        z->used = 0;
        tc_store_scan();
        boot_shell("build/shell/launcher_probe.t9");
        if (round == 0) {
            a->used = z->used = 1;
            tc_store_scan();
            boot_shell("build/shell/launcher_probe.t9");
            expect_state("games", tc_sys_tr("Мои игры"), a > z ? "cov_tiny" : "cov_blocks");
        } else {
            z->used = 1;
            tc_store_scan();
            boot_shell("build/shell/launcher_probe.t9");
            CHECK(!strcmp(probe().mode, "arrived") && probe().items == 1);
        }
        p = probe();
        if (p.bad) printf("  %dx%d: %d draw calls outside the screen on the added games, first: %s\n", b->w, b->h, p.bad, p.bad_what);
        CHECK_EQ(p.bad, 0);
        if (round) tap(TC_BTN_B);
        CHECK(!strcmp(probe().mode, "games"));
    }
}

static void sweep_sizes(void) {
    add("cov-max", "build/cover/cov_max.t9", 0);
    add("cov-blocks", "build/cover/cov_blocks.t9", 0);
    add("cov-tiny", "build/cover/cov_tiny.t9", 0);
    add("longest", "build/shell/long.t9", 1);
    static const char *const openers[] = { "op1", "op2", "op3", "op4", "op5", "op6" };
    for (int i = 0; i < 6; i++) { char path[64]; snprintf(path, sizeof path, "build/launch/prog_op%d.t9", i + 1); add(openers[i], path, 1); }
    tc_store_scan();
    boot_shell("build/shell/launcher_probe.t9");
    CHECK(!strcmp(probe().mode, "games") && !strcmp(probe().shelf, "My games"));
    static const uint16_t sizes[][2] = { {96, 64}, {128, 64}, {128, 128}, {160, 128}, {160, 240}, {200, 96}, {200, 200}, {240, 240}, {250, 122},
                                         {296, 128}, {320, 240}, {384, 168}, {400, 128}, {400, 240},
                                         {240, 400}, {480, 272}, {640, 480}, {800, 480} };
    for (int l = 0; l < TC_LANGS; l++) {
        tc_set_lang(l);
        for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
            tc_board b = tb_240;
            b.w = sizes[i][0];
            b.h = sizes[i][1];
            b.has_menu_button = 1;
            walk_screens(&b);
        }
        walk_screens(launcher_small());
    }
    tc_set_lang(TC_LANG_EN);
}

static void test_space(void) {
    CHECK(find("cov-max") != NULL);
    CHECK_EQ(tb_select(tb_find("esp32s3-ls027b7dh01-400x240")), 0);
    boot_shell("build/shell/launcher_probe.t9");
    menu_row(2);
    CHECK(!strcmp(probe().mode, "space"));
    tap(TC_BTN_A);
    CHECK(!strcmp(probe().mode, "space"));
    tap(TC_BTN_DOWN);
    tap(TC_BTN_A);
    CHECK(find("cov-max") != NULL);
    tap(TC_BTN_A);
    CHECK(find("cov-max") == NULL);
    CHECK(find("cov-blocks") != NULL && find("longest") != NULL);
    tap(TC_BTN_A);
    CHECK(!strcmp(probe().mode, "space"));
    tap(TC_BTN_B);
    CHECK(!strcmp(probe().mode, "groups") || !strcmp(probe().mode, "games"));
}

static void test_storage(void) {
    st_on = 1;
    st_deleted[0] = 0;
    menu_row(2);
    CHECK(!strcmp(probe().mode, "space"));
    tap(TC_BTN_DOWN);
    tap(TC_BTN_DOWN);
    tap(TC_BTN_DOWN);
    tap(TC_BTN_A);
    tap(TC_BTN_A);
    CHECK(st_deleted[0] == 0);
    tap(TC_BTN_UP);
    tap(TC_BTN_A);
    tap(TC_BTN_X);
    CHECK(!strcmp(st_deleted, "u/big.gb"));
    CHECK_EQ(st_with_saves, 1);
    tap(TC_BTN_A);
    tap(TC_BTN_B);
    CHECK(!strcmp(probe().mode, "groups") || !strcmp(probe().mode, "games"));
    st_on = 0;
}

static void test_platform_on_shelf(void) {
    add("taglua", "build/shell/taglua.t9", 1);
    add("tagprog", "build/shell/tagprog.t9", 1);
    add("d_tag", "build/shell/data_tag.t9", 1);
    tc_store_scan();
    boot_shell("build/shell/launcher_probe.t9");
    probe_t p = probe();
    CHECK(strstr(p.names, "|Tag shelf=3|") != NULL && strstr(p.names, "Tag player") == NULL);
    if (!strstr(p.names, "|Tag shelf=3|")) printf("  groups: %s\n", p.names);
    to_item("Tag shelf", "Tag data");
    to_item("Tag shelf", "Tag player");
    tc_file_offer("a file.tg", 5000);
    frames(2);
    expect_state("open", "Programs", "Cart program");
    CHECK_EQ(probe().items, 1);
    tap(TC_BTN_B);
    for (int i = 0; i < FILES; i++)
        if (files[i].used && (!strcmp(files[i].key, "taglua") || !strcmp(files[i].key, "tagprog") || !strcmp(files[i].key, "d_tag"))) { free(files[i].data); files[i].data = NULL; files[i].used = 0; }
    tc_store_scan();
    boot_shell("build/shell/launcher_probe.t9");
}

static void test_page_launch(void) {
    add("ai-one", "build/launch/ai_one.t9", 0);
    tc_store_scan();
    file_t *f = find("ai-one");
    CHECK_EQ(tc_cart_launch(f->data, f->len), 0);
    frames(2);
    leave_program("ai-one");
    CHECK(!strcmp(probe().mode, "groups") || !strcmp(probe().mode, "games"));
    CHECK(strstr(probe().names, "Recent=") != NULL);
    to_item("Recent", "AI one");
    add("p/mine3", "build/launch/ab_one.t9", 0);
    f = find("ai-one");
    free(f->data); f->data = NULL; f->used = 0;
    tc_store_scan();
    boot_shell("build/shell/launcher_probe.t9");
    expect_state("arrived", "new", "Arduboy one");
    tap(TC_BTN_B);
    expect_state("games", "My games", "Arduboy one");
    free(find("p/mine3")->data); find("p/mine3")->data = NULL; find("p/mine3")->used = 0;
    tc_store_scan();
    boot_shell("build/shell/launcher_probe.t9");
    add("ai-one", "build/launch/ai_one.t9", 0);
    add("p/mine3", "build/launch/ab_one.t9", 0);
    tc_store_scan();
    f = find("ai-one");
    CHECK_EQ(tc_cart_launch(f->data, f->len), 0);
    frames(2);
    leave_program("ai-one");
    expect_state("games", "My games", "AI one");
    free(find("p/mine3")->data); find("p/mine3")->data = NULL; find("p/mine3")->used = 0;
    free(f->data); f->data = NULL; f->used = 0;
    tc_store_scan();
    boot_shell("build/shell/launcher_probe.t9");
}

static void test_open_file(void) {
    add("d/cartprog/User data", "build/shell/data_user.t9", 0);
    file_t *user = find_any("d/cartprog/User data");
    user->used = 0;
    tc_store_scan();
    boot_shell("build/shell/launcher_probe.t9");
    file_answers = 0;
    tc_file_offer("User data.tst", 5000);
    frames(2);
    expect_state("open", "Programs", "Cart program");
    tap(TC_BTN_A);
    expect_state("open_ask", "User data.tst", "Cart program");
    tap(TC_BTN_B);
    CHECK(!strcmp(file_opened, "cartprog"));
    CHECK(tc_file_name() == NULL);
    frames(70);
    expect_state("games", "My games", "User data");
    CHECK(!strcmp(tc_program_id(), "launcher"));
    user->used = 0;
    tc_store_scan();
    boot_shell("build/shell/launcher_probe.t9");
    tc_file_offer("User data.tst", 5000);
    frames(2);
    expect_state("open_ask", "User data.tst", "Cart program");
    tap(TC_BTN_A);
    frames(70);
    CHECK(!strcmp(tc_program_id(), "cartprog/User data"));
    leave_program("cartprog/User data");
    tc_file_offer("other.zzz", 5000);
    frames(2);
    expect_state("open", "Programs", "Cart program");
    tap(TC_BTN_A);
    tap(TC_BTN_SELECT);
    expect_state("open", "Programs", "Cart program");
    menu_row(1);
    expect_state("open", "Programs", "Cart program");
    CHECK(!tc_shell_rx_active());
    int before = file_answers;
    tap(TC_BTN_B);
    CHECK(!strcmp(file_opened, "-") && file_answers == before + 1);
    expect_state("games", "My games", "User data");
    CHECK(tc_file_name() == NULL);
    add("d/cartprog/User data 2", "build/shell/data_user2.t9", 0);
    find_any("d/cartprog/User data 2")->used = 0;
    install_as = "d/cartprog/User data 2";
    tc_store_scan();
    tc_file_offer("User data 2.tst", 5000);
    frames(2);
    tap(TC_BTN_A);
    frames(70);
    CHECK(!strcmp(tc_program_id(), "cartprog/User data 2"));
    leave_program("cartprog/User data 2");
    install_as = "d/cartprog/User data";
    tc_file_offer("User data.tst", 5000);
    frames(2);
    tap(TC_BTN_A);
    frames(70);
    CHECK(!strcmp(tc_program_id(), "cartprog/User data"));
    leave_program("cartprog/User data");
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
    boot_shell("build/shell/launcher_probe.t9");
    test_shelves_and_launch();
    test_columns_and_plain_launch();
    test_delete();
    test_with_image();
    test_add_ways();
    test_receive();
    test_receive_lease();
    test_other_programs();
    test_shelf_names();
    test_open_file();
    test_platform_on_shelf();
    test_page_launch();
    test_unfit();
    sweep_sizes();
    test_space();
    test_storage();
    test_storage_api();
    tb_select(tb_find("esp32s3-ls027b7dh01-400x240"));
    printf(test_failures ? "test_shell: %d FAILED\n" : "test_shell: all passed\n", test_failures);
    return test_failures != 0;
}
