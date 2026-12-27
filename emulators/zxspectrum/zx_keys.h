#ifndef ZX_KEYS_H
#define ZX_KEYS_H
#include "zx.h"
void zk_set_map(const uint8_t *keys9);          /* Key codes for LEFT, RIGHT, UP, DOWN, A, B, X, Y and START (255 means no key). */
void zk_script(const uint16_t *quads, int n);   /* Scripted presses, 4 values each: first frame, frames held, key code 1, key code 2 (255 means no key). */
void zk_frame(const uint8_t *buttons, const uint8_t *nav);
void zk_osk_toggle(void);
int zk_osk_open(void);
int zk_osk_x(void);
int zk_osk_y(void);
int zk_osk_code(int x, int y);
int zk_osk_latched(int code);
const char *zk_label(int code);
void osk_draw(void);
#endif
