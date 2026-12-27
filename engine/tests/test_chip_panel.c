#include "chip_harness.h"
#include "boards.h"

static int dirty_rows;
static void pd_draw(void) { tc_cls(0); tc_color(1); for (int r = 0; r < dirty_rows; r++) tc_pset(0, r, 1); }
static const tc_program panel_prog = { NULL, w_update, pd_draw };

void test_chip_panel(void) {
    CHECK_EQ(tc_board_set(tc_catalog_find("esp32s3-ls027b7dh01-400x240")), 0);
    work_ops = 100;
    dirty_rows = 0;
    restart(&panel_prog);
    CHECK_EQ(step(0), 1);
    CHECK_EQ(tc_chip_frame_cost().panel_us, 0u);
    dirty_rows = 240;
    CHECK_EQ(step(17), 1);
    CHECK_EQ(tc_chip_frame_cost().panel_us, 24964u);                    /* All rows are dirty: 12482 bytes x 8 bits / 4 MHz. */
    CHECK(tc_chip_frame_cost().total_us < 4000u);
    CHECK_EQ(tc_chip_frame_cost().period_us, 24964u);
    dirty_rows = 0;
    CHECK_EQ(step(17), 1);
    CHECK_EQ(tc_chip_frame_cost().panel_us, 24964u);
    dirty_rows = 10;
    CHECK_EQ(step(17), 1);
    CHECK_EQ(tc_chip_frame_cost().panel_us, 1044u);                     /* 10 rows x 52 bytes + 2 bytes per frame = 522 bytes. 522 bytes x 8 bits / 4 MHz. */
    CHECK_EQ(tc_chip_frame_cost().period_us, tc_chip_frame_cost().total_us > 1044u ? tc_chip_frame_cost().total_us : 1044u);
    CHECK_EQ(step(17), 1);
    CHECK_EQ(tc_chip_frame_cost().panel_us, 0u);
    CHECK_EQ(tc_board_set(tc_catalog_find("esp32-ssd1306-128x64")), 0);       /* I2C OLED 128x64: 1024 bytes x 9 bits / 400 kHz. The bus blocks the CPU. */
    restart(&panel_prog);
    CHECK_EQ(step(0), 1);
    tc_chip_cost c = tc_chip_frame_cost();
    CHECK_EQ(c.panel_us, 0u);
    dirty_rows = 64;
    CHECK_EQ(step(33), 1);
    c = tc_chip_frame_cost();
    CHECK_EQ(c.panel_us, 23040u);
    CHECK_EQ(c.total_us, c.lua_us + c.pixel_us + c.present_us + c.frame_us + c.ccall_us + c.hostcall_us);
    CHECK_EQ(c.period_us, c.total_us + c.panel_us);
    CHECK_EQ(tc_board_set(tc_catalog_find("esp32s3-headless")), 0);
}
