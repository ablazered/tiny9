/* SMS, Game Gear, SG-1000. Time is in Z80 cycles from the frame start (cpu.t), 228 per line. Line 0 is the first picture line. */
#ifndef SEGA_H
#define SEGA_H
#include <stdint.h>

enum { SG_SMS, SG_GG, SG_1000 };                                       /* Machine type, in the order of the extensions "sms gg sg" (pack.sh). */
enum { SG_UP = 1, SG_DOWN = 2, SG_LEFT = 4, SG_RIGHT = 8, SG_B1 = 16, SG_B2 = 32, SG_PAUSE = 64 };   /* PAUSE is START on the Game Gear */
enum { SG_ROM_MAX = 1 << 20, SG_LINE_T = 228, SG_W = 256, SG_H = 240, SG_SRAM = 32768 };

int sg_load(const uint8_t *rom, uint32_t len, int machine, int pal);   /* Returns 0, or -1 with the message in sg_error(). The ROM is not copied and must stay in memory. */
const char *sg_error(void);
void sg_frame(int pad, int render);                                    /* render 0: no picture is drawn, but the sprite flags are set. */
int sg_sound(const int16_t **out);
int sg_machine(void);
int sg_lines(void);
uint32_t sg_id(void);                                                  /* CRC-32 of the ROM */
uint8_t *sg_sram(uint32_t *len);                                       /* Battery RAM. len is 0 until the game enables the RAM for the first time. */
int sg_sram_dirty(void);                                               /* Returns 1 once after the game writes to the battery RAM. */
extern void (*sg_debug_putc)(int c);                                   /* Receives the SDSC debug console bytes (port 0xFD) of test ROMs. 0: no receiver. */
void sg_state_hash(uint32_t *h);

/* Pixels: 0..31 CRAM (+PX_FRONT: over sprites). PX_TMS and up: TMS9918 (first: border). PX_TONE+0..127: tones above a mid-picture change. */
enum { PX_TMS = 32, PX_DARK = 48, PX_LIGHT = 49, PX_FRONT = 64, PX_TONE = 128 };
extern uint8_t sg_pixels[SG_W * SG_H];
extern uint32_t vdp_sprites[SG_H][8];
extern uint16_t *vdp_colors;                                          /* Output buffer for the picture colors, SG_W per line, RGB565. 0: no output. */
void vdp_again(void);
extern uint8_t vdp_tones[256];
extern uint32_t vdp_spread[256][2];
int vdp_new_picture(void);                                             /* Returns 0 when the last frame has the same picture as the frame before and nothing is drawn. */
static inline int sg_tone(int x, int y) { if (sg_machine() == SG_GG && (x < 48 || x > 207 || y < 24 || y > 167)) return 0; return vdp_tones[sg_pixels[y * SG_W + x]] | (vdp_sprites[y][x >> 5] >> (x & 31) & 1) << 7; }
extern uint8_t vdp_irq;
void vdp_reset(int machine, int pal);
int vdp_line(int line, int total, int render);                         /* Called at the start of every line. A result of 0 or more: call vdp_due() that many cycles later (for an interrupt). */
void vdp_due(void);
void vdp_ctrl(uint8_t v, int32_t t);
void vdp_data(uint8_t v);
uint8_t vdp_status(int32_t t);
uint8_t vdp_read(void);
uint8_t vdp_vcount(int line);
int vdp_height(void);

/* TMS9918 modes: draws one line into row (PX_TMS + color) and the sprites into mask. row 0: only the sprite flags are set. */
void tms_line(const uint8_t *reg, const uint8_t *vram, int line, uint8_t *row, uint32_t *mask, uint8_t *status);
extern const uint8_t TMS_LUM[16];

#include "../common/sn76489.h"
#endif
