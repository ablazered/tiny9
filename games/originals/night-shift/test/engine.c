#include "tc.h"
#include "blit.h"
#include "gray.h"
#include "board.h"
#include <string.h>
void tc_host_save_load(uint8_t *b, int n) { (void)b; (void)n; }
void tc_host_save_store(const uint8_t *b, int n) { (void)b; (void)n; }
int test_screen(int w, int h) { static tc_board b; b = *tc_board_now(); b.w = w; b.h = h; b.panel_frame_bytes = b.panel_row_bytes * (uint32_t)h + 64; return tc_board_set(&b) ? -1 : tc_set_screen(w, h); }
const unsigned char *test_fb(void) { return tc_framebuffer(); }
void cls(int c) { tc_cls(c >= 5); }
void color(int c) { tc_color(c >= 5); }
void blit(const void *s, int w, int h, int x, int y, int f) { const tc_sprite p = {.bits = s, .mask = 0, .w = (uint16_t)w, .h = (uint16_t)h}; tc_blit(&p, x, y, f); }
int gray(void *g, int n, const void *view, int vl, int mode, int lo, int hi) { int32_t v[6]; (void)vl; tc_gray_show(); memcpy(v, view, sizeof v); if ((v[3] - 1) * v[4] + v[2] > n) return -1; return tc_gray_begin(g, v[4], v[0], v[1], v[2], v[3], v[5], mode, lo >> 1, hi >> 1); }
void gray_show(void) { tc_gray_show(); }
int reflect(int row, int wet, const void *map, int ml, const void *a, int al) { float v[5] = {0}; (void)ml; memcpy(v, a, (size_t)al); return tc_reflect(row, wet, map, v); }
int smear(void *t, int n, const void *a, int al) { float v[3]; (void)al; memcpy(v, a, sizeof v); return tc_smear(t, n, v[0], v[1], v[2]); }
