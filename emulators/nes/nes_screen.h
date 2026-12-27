#ifndef NES_SCREEN_H
#define NES_SCREEN_H
#include <stdint.h>
void ns_open(void);
const uint8_t *ns_palette(void);              /* 256-entry palette for blit_pal. Entry 0 is the backdrop of the last drawn frame. */
void ns_draw(int threshold_default);          /* Draws the last emulated NES picture. Call every frame: the player can change the picture mode at any time. */
#endif
