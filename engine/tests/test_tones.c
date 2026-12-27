#include <stdio.h>
#include <string.h>
#include "tc.h"
#include "tc_state.h"
#include "tones.h"
#include "pic.h"

static int failures, on;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
int tc_host_setting_load(const char *key, int max) { (void)max; return strcmp(key, "tones") ? -1 : on; }
void tc_host_setting_store(const char *key, int v) { if (!strcmp(key, "tones")) on = v; }
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

static uint8_t pix4[2 * 8], pal[64];
static uint16_t rgb[3 * 2] = { 0xF800, 0x07E0, 0x001F, 0xFFFF, 0x0000, 0x8410 };
static int colors, asked;
static void draw(void) {
    asked = tc_tones_ask();
    tc_cls(0); tc_color(1);
    tc_rectfill(0, 0, 40, 40);
    if (!colors) return;
    tc_blit_pal(pix4, sizeof pix4, 4, 8, 2, 10, 10, pal, sizeof pal, TC_PAL_BPP4 | TC_PAL_COLOR);
    tc_blit_pal((const uint8_t *)rgb, sizeof rgb, 3, 2, 6, 20, 20, NULL, 0, TC_PAL_RGB565 | TC_PAL_COLOR);
    tc_pset(21, 20, 0);
}
static const tc_program prog = { NULL, NULL, draw };
static uint32_t now;
static void frames(void) { for (int i = 0; i < 4; i++) { now += 17; tc_advance(now); } }
static uint32_t at(int x, int y) {                  /* 0xFFBBGGRR color of a program screen pixel, or 0 without a tone frame. */
    const uint32_t *f = tc_tones_frame();
    const int s = tc.scale, ox = (tc_phys_w() - tc.w * s) / 2, oy = (tc_game_h() - tc.h * s) / 2;
    return f ? f[(oy + y * s) * tc_phys_w() + ox + x * s] : 0;
}
int main(void) {
    static uint8_t dots[2][TC_BOARD_MAX_SCREEN];
    for (int i = 0; i < 16; i++) { pal[4 * i] = 0x30; pal[4 * i + 1] = 0x20; pal[4 * i + 2] = 0x10; }
    pal[4 + 3] = 1;
    for (int i = 0; i < 16; i++) pix4[i] = 0x21;
    if (tc_board_set(tc_catalog_find("esp32s3-axs15231b-480x320"))) { puts("FAIL: no color board"); return 1; }
    on = 1; tc_run(&prog); frames();
    CHECK(asked == 0 && !tc_tones_offered() && tc_tones_frame() == NULL);
    tc_tones_set(1);
    CHECK(tc_tones() == 0);
    tc_tones_debug(1);
    for (colors = 0; colors < 2; colors++) {
        on = 1; tc_run(&prog); frames();
        CHECK(asked == 1 && tc_tones_offered() && !tc_pic_used());
        memcpy(dots[colors], tc.fb, (size_t)tc.stride * (size_t)tc.h);
    }
    CHECK(tc_tones_frame() != NULL);
    CHECK(at(10, 10) == 0xFF302010u && at(11, 10) == 0 && at(12, 17) == 0xFF302010u && at(14, 10) == 0 && at(10, 18) == 0);
    CHECK(at(20, 20) == 0xFF0000FFu && at(21, 20) == 0 && at(22, 20) == 0xFFFF0000u && at(20, 21) == 0xFFFFFFFFu && at(21, 21) == 0xFF000000u);
    dots[0][20 * tc.stride + 21 / 8] &= (uint8_t)~(0x80 >> (21 & 7));
    CHECK(!memcmp(dots[0], dots[1], (size_t)tc.stride * (size_t)tc.h));
    tc_tones_set(0); frames();
    CHECK(asked == 0 && tc_tones_frame() == NULL);
    on = 1;
    if (tc_board_set(tc_catalog_find("esp32s3-ls027b7dh01-400x240"))) { puts("FAIL: no LS027B7DH01"); return 1; }
    tc_run(&prog); frames();
    CHECK(asked == 0 && tc_tones_frame() == NULL && on == 1);
    puts(failures ? "test_tones FAILED" : "test_tones: all passed");
    return failures != 0;
}
