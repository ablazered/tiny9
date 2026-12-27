#ifndef TC_FX_PART_H
#define TC_FX_PART_H
#include "fx.h"
#include "tc_state.h"

uint32_t fx_rand(void);                      /* Random stream of the effects, separate from the program's rnd(). */
int fx_rand_range(int lo, int hi);
int fx_sin(int turns16);                     /* 16.16 sine of an angle in 1/65536 turns. Integer math gives the same result on every target. */
int fx_cos(int turns16);
int fx_scale(void);                          /* 16.16 scale from 30 fps to the game's frame rate: 65536 at 30 fps, 32768 at 60 fps. */
int fx_ticks(int frames30);                  /* Converts frames at 30 fps to update frames at the game's rate (at least 1). */
int fx_bayer4(int x, int y);
int fx_bayer8(int x, int y);
void fx_dither_level(int level64, int ink);  /* Draws ink (or paper) over the whole frame where the 8x8 dither is below level64 (65 = all). */
void fx_transition_update(void);
void fx_transition_draw(void);

typedef struct { int color, cam_x, cam_y, clip_x0, clip_y0, clip_x1, clip_y1, opaque, font; uint8_t pat[8], skip[8]; } fx_pen;
void fx_pen_begin(fx_pen *save, int ink);    /* Saves the drawing state and sets solid ink (or paper) with no pattern and no clip. */
void fx_pen_end(const fx_pen *save);

void fx_particles_update(void);
void fx_particles_draw(void);
void fx_particles_reset(void);
int fx_particles_manual(void);               /* Returns 1 when the game drew the particles itself since the last call, and clears the flag. */
void fx_popups_update(void);
void fx_popups_draw(void);
void fx_popups_reset(void);
int fx_active_world(void);
int fx_active_popups(void);
#endif
