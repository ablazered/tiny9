/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef DOOM_LOOP_H
#define DOOM_LOOP_H
#include <stdint.h>

#ifndef DL_ZONE_KB
#define DL_ZONE_KB 1280
#endif
enum {
    DL_GAMMA = 4,           /* Default usegamma (0..4). The 1-bit picture at gamma 0 is too dark. */
    DL_FPS = 35,
};

/* buttons: bit i is button i of the engine (BTN_LEFT 0, RIGHT 1, UP 2, DOWN 3, A 4, B 5, X 6, Y 7, START 8, SELECT 9) */
void dl_update(unsigned held);   /* Runs one startup step per call until the game starts. After that, reads the buttons and runs one tic (no tic during the screen melt). */
void dl_draw(void);
int dl_started(void);
int dl_updates(void);
extern const char *dl_iwad;    /* WAD file name that Doom opens ("freedoom1.wad"). The libc of the cart maps the name to the data cart. */
uint32_t dl_picture_hash(void);
uint32_t dl_state_hash(void);
uint32_t dl_world_hash(void);

#endif
