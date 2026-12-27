/* Real colors for color displays, a debug mode: only a host that calls tc_tones_debug(1) shows its row in the settings. A pixel's bit in plane tc.over is set when black or white was drawn there after the color. */
#ifndef TC_TONES_H
#define TC_TONES_H
#include <stdint.h>
#ifdef TC_TRUE_TONES
#define TC_OVER tc.over
void tc_tone_px(int x, int y, uint32_t rgb);             /* x, y: a logical pixel inside the screen. rgb: 0x00RRGGBB. */
void tc_tones_debug(int on);                             /* Allows the mode. Off by default: tc_tones() is then always 0. Call before the program starts. */
void tc_tones_begin(void);
void tc_tones_load(void);
int tc_tones_ask(void);                                  /* For a program's realcolors(). Returns tc_tones() and makes the settings show the row for real colors. */
int tc_tones_offered(void);                              /* 1: the settings have a row for the mode. */
int tc_tones(void);
void tc_tones_set(int on);
const uint32_t *tc_tones_frame(void);                    /* The display after tc_advance, 0xFFBBGGRR per pixel (RGBA bytes). 0: show the tc_screen bit. NULL: show only the tc_screen bits. */
#else
#define TC_OVER NULL
static inline int tc_tones(void) { return 0; }
static inline int tc_tones_ask(void) { return 0; }
#endif
#endif
