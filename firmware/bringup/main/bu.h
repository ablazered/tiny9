#ifndef BU_H
#define BU_H
#include <stdint.h>
#include <stddef.h>
#include "t9_pins.h"

/* 1 bit per pixel, MSB first, ink = 1, stride (w+7)/8, 4-byte aligned. This is the layout of tc_screen(). */
/* ink, paper: 0xRRGGBB colors of a color panel. 0 and 0 select the driver's default black on white. 1-bit panels ignore both. */
typedef struct { uint8_t *bits; int w, h, stride; uint32_t ink, paper; } bu_frame;
int bu_frame_init(bu_frame *f, int w, int h);
void bu_fill(bu_frame *f, int x, int y, int w, int h, int ink);
void bu_pattern(bu_frame *f);
void bu_buttons_draw(bu_frame *f, uint32_t mask);

/* Panel driver. tick runs every frame as the panel keep-alive. */
typedef struct { const char *panel; int (*init)(const t9_panel_pins *p); void (*present)(const bu_frame *f); void (*tick)(uint32_t now_ms); } bu_driver;
extern const bu_driver bu_drv_ls027b7dh01, bu_drv_oled, bu_drv_st7305_42, bu_drv_st7305_29, bu_drv_axs15231b, bu_drv_none;

/* Drives an I2C expander pin. Returns 0, or -1 without a responding expander. Call bu_buttons_init() first to set up the expander. */
int bu_expander_out(int bit, int level);

/* Backlight of a panel with a `bl` pin, 1..100 percent. Uses LEDC timer 0 and channel 0, PWM at the panel's bl_hz. */
void bu_backlight(const t9_panel_pins *p, int percent);

void bu_buttons_init(void);
uint32_t bu_buttons_read(void);                                /* Bit i is set while button i of T9_BTN_LIST is pressed. */
const char *bu_button_name(int i);
void bu_beep(void);
#endif
