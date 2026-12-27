#ifndef TC_PIC_H
#define TC_PIC_H
#include <stdint.h>

/* Cycle order of the menu and MENU + LEFT / RIGHT. Mode ids are stored per program (host setting "pic:<program id>"). */
enum { TC_PIC_THRESHOLD, TC_PIC_TONES, TC_PIC_BAYER, TC_PIC_CONTRAST, TC_PIC_ATKINSON, TC_PIC_MODES };
/* Bayer with grays up to TC_CONTRAST_LO black and from TC_CONTRAST_HI white. Fixed for all pictures, so static objects keep their tone. */
enum { TC_CONTRAST_LO = 32, TC_CONTRAST_HI = 208 };

enum { TC_PAL_BPP8 = 0, TC_PAL_BPP4 = 1, TC_PAL_BPP2 = 2, TC_PAL_DEPTH_MASK = 3, TC_PAL_RGB565 = 3, TC_PAL_BACKDROP = 32, TC_PAL_COLOR = 64, TC_PAL_PREFER_SHIFT = 8, TC_PAL_PREFER_MASK = 15 };
#define TC_PAL_PREFER(mode) (((mode) + 1) << TC_PAL_PREFER_SHIFT)

/* Draws a w x h picture of palette indices (MSB first) in the player's mode. pal: 2^depth entries, 0x00RRGGBB LE. Returns 0, -1 on bad arguments. */
/* TC_PAL_COLOR: real colors only, dots unchanged, no-op without color. Palette bit 24: skip entry. TC_PAL_RGB565 (LE) requires TC_PAL_COLOR. */
int tc_blit_pal(const uint8_t *pix, int pix_len, int w, int h, int stride, int x, int y, const uint8_t *pal, int pal_len, int flags);

/* Mode in force: the player's choice for this program, else the mode requested in the program's last call, else TC_PIC_TONES. */
int tc_pic_mode(void);
void tc_pic_mode_set(int mode);                  /* The player's choice for this program. It is stored. */
void tc_pic_mode_step(int dir);
const char *tc_pic_mode_name(int mode, int big); /* big: the full name, else a short one for a small screen */
int tc_pic_used(void);
int tc_pic_use(int prefer);

void tc_pic_run_start(void);
const char *tc_setting_key(const char *prefix); /* "<prefix><program id>" for tc_host_setting_load/store, NULL without a program id (core/sys.c) */
unsigned tc_pic_palette_builds(void);
#endif
