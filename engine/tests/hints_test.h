#ifndef HINTS_TEST_H
#define HINTS_TEST_H
#include "boards.h"
#include <stdio.h>
#include <stdlib.h>
#include "run_host.h"
#include "tc_state.h"
#include "board.h"

enum { STRIP = 12, ICON_INK = 46 };                  /* Ink pixels of the battery icon: 40 for the 15 x 7 outline and 6 for the 2 x 3 terminal. Each lit segment adds 6. */

extern int fake_mv;                                  /* -1 = battery cannot be read */

static const char GAME[] =
    "-- hints: yes\n"
    "mode = 0\n"
    "function _init() dset(0, height()) dset(1, pcall(screen, 400, 240) and 1 or 0) end\n"
    "function _update60()\n"
    "  if btnp(5) then mode = (mode + 1) % 3 end\n"
    "  if mode == 0 then hints{A = 'place', B = 'delete', X = 'symmetry', lr = 'rotate'}\n"
    "  elseif mode == 1 then hints{A = 'launch', start = 'stage', select = 'map'}\n"
    "  else hints({A = 'select', dpad = 'move cursor', Y = 'back'}, 'pin') end\n"
    "end\n"
    "function _draw() fillp(0x5a5a) rectfill(-50, -50, 600, 500, 7) fillp() rectfill(0, 0, 0, 500, 7) end\n";
static const char PLAIN[] =
    "function _init() dset(0, height()) end\n"
    "function _update60() hints({A = 'place'}, 'pin') end\n"
    "function _draw() fillp(0x5a5a) rectfill(-50, -50, 600, 500, 7) fillp() end\n";

static inline int screen_px(int x, int y) { return (tc_screen()[y * tc_phys_stride() + (x >> 3)] >> (7 - (x & 7))) & 1; }
static inline int hatch(int x, int y) { return ((0x5a5a >> (15 - ((y & 3) * 4 + (x & 3)))) & 1) == 0; }   /* fillp pattern: rectfill skips the pixels with a set bit and draws ink on the others. */

static inline int ink(int x0, int y0, int x1, int y1) {
    int n = 0;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += screen_px(x, y);
    return n;
}
static inline int strip_ink(void) { return ink(0, tc_phys_h() - STRIP, tc_phys_w(), tc_phys_h()); }
static inline int icon_ink(int y0, int y1) { return ink(tc_phys_w() - 18, tc_phys_h() - STRIP + y0, tc_phys_w() - 1, tc_phys_h() - STRIP + y1); }
static inline int differs_from_hatch(int y0, int y1) {
    int d = 0;
    for (int y = y0; y < y1; y++) for (int x = 1; x < tc_phys_w(); x++) d += screen_px(x, y) != hatch(x, y);
    return d;
}

static inline void save_bin(const char *name) {
    char path[160];
    snprintf(path, sizeof path, "build/hints/%s-%dx%d.bin", name, tc_phys_w(), tc_phys_h());
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(tc_screen(), 1, (size_t)tc_phys_bytes(), f); fclose(f); }
}

static inline void select_board(int b) { CHECK_EQ(tb_select(b), 0); }

#endif
