#include "boards.h"
#include <stdio.h>
#include <stdlib.h>
#include "run.h"
#include "store.h"
#include "test.h"

int test_failures;

static uint8_t save_img[TC_SAVE_SIZE], *shell;
static uint32_t shell_len, clock_ms;
static int shell_starts, opens;
static char opened[64];

void tc_host_store_list(tc_store_item_fn item) { (void)item; }
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) { (void)key; (void)buf; (void)cap; return -1; }
int tc_host_store_put(const char *key, const uint8_t *buf, uint32_t len) { (void)key; (void)buf; (void)len; return -1; }
int tc_host_store_delete(const char *key) { (void)key; return -1; }
uint32_t tc_host_store_free(void) { return 1u << 20; }
void tc_host_save_load(uint8_t *buf, int len) { memcpy(buf, save_img, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { memcpy(save_img, buf, (size_t)len); }
void tc_host_exit_to_shell(void) { shell_starts++; CHECK_EQ(tc_run_shell(shell, shell_len), 0); }
void tc_host_file_open(const char *program_id) { opens++; snprintf(opened, sizeof opened, "%s", program_id ? program_id : "(null)"); }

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

static void frames(int n) { while (n-- > 0) tc_advance(clock_ms += 34); }
static void tap(uint32_t mask) { tc_set_buttons(mask); frames(1); tc_set_buttons(0); frames(1); }

/* Stub shell save offsets: 0 = sys_file() name in _init, 128 = current sys_file() name, 256 = last sys_file_open result ("<nil>" for nil) */
static void seen(int off, char *out, int cap) {
    uint8_t raw[128];
    tc_save_get(off, raw, sizeof raw);
    int n = raw[0] < cap ? raw[0] : cap - 1;
    memcpy(out, raw + 1, (size_t)n);
    out[n] = 0;
}
static int32_t last_open(void) { int32_t r; tc_save_get(256, &r, 4); return r; }

int main(void) {
    shell = slurp_file("build/launch/shell_file.t9", &shell_len);
    char name[128];

    static const char *const game =
        "function _init() if sys_file ~= nil or sys_file_open ~= nil then error('visible') end end function _update() end function _draw() end";
    CHECK_EQ(tc_run_lua(game, (uint32_t)strlen(game)), 0);
    frames(2);
    CHECK(tc_run_error() == NULL);
    CHECK(tc_file_name() == NULL);

    tc_file_offer("Tetris (World).gb", 1234);
    CHECK_EQ(tc_file_size(), 1234);
    CHECK_EQ(shell_starts, 1);
    frames(2);
    seen(0, name, sizeof name);
    CHECK(!strcmp(name, "Tetris (World).gb"));
    tap(TC_BTN_A);
    CHECK_EQ(opens, 1);
    CHECK(!strcmp(opened, "gameboy"));
    CHECK_EQ(last_open(), 0);
    seen(128, name, sizeof name);
    CHECK(!strcmp(name, "<nil>"));
    CHECK_EQ(shell_starts, 1);
    tap(TC_BTN_A);
    CHECK_EQ(opens, 1);
    CHECK_EQ(last_open(), -1);

    tc_file_offer("game.sms", 1234);
    CHECK_EQ(shell_starts, 2);
    frames(2);
    tap(TC_BTN_B);
    CHECK_EQ(opens, 2);
    CHECK(!strcmp(opened, "(null)"));
    CHECK_EQ(last_open(), 0);

    /* The cut at TC_FILE_NAME_MAX bytes keeps UTF-8 characters whole: "x" and 31 two-byte letters are 63 bytes, the 32nd letter ends at byte 65. */
    char longname[160] = "x";
    for (int i = 0; i < 40; i++) strcat(longname, "\xd0\xb6");
    tc_file_offer(longname, 1234);
    frames(2);
    seen(0, name, sizeof name);
    CHECK_EQ((int)strlen(name), 63);
    CHECK(!strncmp(name, longname, 63));
    tc_file_open(NULL);

    char rom[160] = "";
    for (int i = 0; i < 9; i++) strcat(rom, "Long Game ");
    strcat(rom, "(USA, Europe) (SGB Enhanced).gbc");
    tc_file_offer(rom, 1234);
    frames(2);
    seen(0, name, sizeof name);
    CHECK((int)strlen(name) <= 64);
    CHECK(!strcmp(name + strlen(name) - 4, ".gbc"));
    CHECK(!strncmp(name, rom, strlen(name) - 4));
    tc_file_open(NULL);

    printf(test_failures ? "test_file_offer: %d FAILED\n" : "test_file_offer: all passed\n", test_failures);
    return test_failures != 0;
}
