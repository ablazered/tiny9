#ifndef SEGA_SCREEN_H
#define SEGA_SCREEN_H
void ss_open(void);                      /* Call at the start of a game. Sets the picture size for the screen. */
void ss_picture(void);                   /* Call after a frame with a new picture. Scales the picture. */
void ss_draw(int threshold_default);
#endif
