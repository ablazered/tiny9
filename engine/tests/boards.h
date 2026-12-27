/* Boards the tests run, by index: 0 LS027B7DH01 400x240 (default), 1 240x240 with S3 limits (not in the catalog), 2 test-small (no wasm, no modem). */
#ifndef TEST_BOARDS_H
#define TEST_BOARDS_H
#include <string.h>
#include "tc.h"

enum { TB_COUNT = 3, TB_LS027B7DH01 = 0, TB_LCD = 1, TB_SMALL = 2 };
static const char *const TB_IDS[TB_COUNT] = { "esp32s3-ls027b7dh01-400x240", "test-240", "test-small" };
static const tc_board tb_240 = { "test-240", "240x240 test display", "test", "esp32s3", "null", 240, 240, 0x101a2e, 0xe8e4d4,
    2416640u, 786432u, 458752u, 1245184u, 7340032u, 65536u, 1, 1, 1, 2, { 530, 270, 4, 180, 400, 1000, 120000, 1300, 2400 }, 0, 8, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1000, 0, 0, 0 };

static inline const tc_board *tb(int i) {
    static tc_board small;
    if (i == TB_LCD) return &tb_240;
    if (i != TB_SMALL) return tc_catalog_find(TB_IDS[i]);
    if (!small.id) { small = *tc_catalog_find("esp32c3-st7567-128x64"); small.id = "test-small"; small.shell = TC_SHELL_LUA; small.heap = 229376u; small.pool = 65536u; small.file_max = 458752u; small.body_max = 1048576u; small.store = 2097152u; small.save = 4096u; }
    return &small;
}
static inline int tb_use(int i);
static inline int tb_select(int i) { return i < 0 || i >= TB_COUNT ? -1 : tc_board_set(tb(i)); }
static inline int tb_use(int i) { int r = tb_select(i); tc_set_screen(tc_phys_w(), tc_phys_h()); return r; }
static inline int tb_find(const char *id) { for (int i = 0; i < TB_COUNT; i++) if (!strcmp(TB_IDS[i], id)) return i; return -1; }
#endif
