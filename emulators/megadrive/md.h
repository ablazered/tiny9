/* Mega Drive (Genesis). The 68000 is Musashi (tools/fetch_core.py makes a small one of it). A line is 3420 master clocks (68000: /7, Z80: /15). Line 0 is the first line of the picture. */
#ifndef MEGADRIVE_H
#define MEGADRIVE_H
#include <stdint.h>
#include "../common/sn76489.h"

enum { MD_UP = 1, MD_DOWN = 2, MD_LEFT = 4, MD_RIGHT = 8, MD_B = 16, MD_C = 32, MD_A = 64, MD_START = 128 };
enum { MD_LINE_T = 228, MD_W = 320, MD_H = 240, MD_SLOT = 0x10000, MD_ROM_MAX = 5 << 20, MD_SRAM = 0x8000 };

typedef int (*md_read_fn)(uint32_t at, uint8_t *dst, uint32_t len);     /* Reads a piece of the ROM file. Returns the number of bytes read, or less than 0 on error. */
/* Returns 0, or -1 (see md_error()). The ROM is read in MD_SLOT pieces on demand. If read is 0, the file is in md_buffer() at offset at. smd: SMD format. */
int md_load(md_read_fn read, uint32_t len, int smd, int at);
uint8_t *md_buffer(void);
int md_is_rom(void);                                                    /* Valid after md_load: the file has the name that a cartridge must have. */
enum { MD_BUFFER = 28 * MD_SLOT };
const char *md_error(void);
void md_frame(int pad, int render);
int md_pal(void);
int md_lines(void);
int md_sound(const int16_t **out);
void md_sound_rate(int32_t z80_cycles_per_sample_256);
uint32_t md_id(void);
uint8_t *md_sram(uint32_t *len);                                        /* Battery RAM. len is 0 if there is none or the game has not accessed it. */
int md_sram_dirty(void);
void md_state_hash(uint32_t *h);
typedef struct { uint32_t unknown_ops, unknown_at, strange, strange_at, loads; } md_counts;     /* strange: accesses to unmapped addresses. loads: ROM pieces read. */
extern md_counts md_count;
int md_stuck(void);                                                     /* Number of consecutive frames in which the 68000 stays within a few bytes with interrupts off. */

uint32_t md_read16(uint32_t a);
void bus_write8(unsigned a, unsigned v);
extern uint8_t md_ram[0x10000];                                         /* Words are in host byte order: byte a is md_ram[a ^ 1]. */

void mz_reset(void);
void mz_power(void);
void mz_run(int32_t until);                                             /* Runs to a time in Z80 cycles from the frame start. The Z80 does not run while its bus is taken or during reset. */
void mz_end_frame(int32_t frame_t);
extern uint8_t mz_ram[0x2000], mz_int, mz_stopped;                      /* mz_int: the interrupt line. mz_stopped: bit 0 means bus taken, bit 1 means reset. */
uint8_t mz_read(uint32_t a);
void mz_write(uint32_t a, uint8_t v);
int32_t mz_now(void);

/* mv_pixels: mv_tones indexes 0..63, +64 shadow, +128 highlight, MP_TONE+0..63 in lines drawn before a color change. mv_sprites: sprite bits. */
enum { MP_TONE = 192 };
extern uint8_t mv_pixels[MD_W * MD_H];
extern uint32_t mv_sprites[MD_H][10];
extern uint16_t *mv_colors;                                            /* Destination of the picture colors, MD_W per line, RGB565. 0: no output. */
void mv_again(void);
extern uint8_t mv_tones[256];
void mv_reset(int pal);
int mv_width(void);
int mv_height(void);
int mv_new_picture(void);
uint32_t mv_read(uint32_t port);                                        /* a word from C00000 + port */
void mv_write(uint32_t port, uint32_t v);
int mv_line(int line, int render);                                      /* Called at the start of a line. Returns the 68000 cycles that a transfer takes from the line. */
void mv_frame_irq(void);
int mv_debt_now(int left);                                              /* Returns the 68000 cycles that a transfer takes from its first line, with `left` cycles remaining in that line. */
int mv_irq(void);
void mv_irq_taken(int level);
int md_line_cycle(void);
void md_irq_changed(void);
void md_steal(void);

/* YM2612. Times are in Z80 cycles from the start of the frame. */
void ym_reset(void);
void ym_reset_at(int32_t t);
void ym_rate(int32_t z80_cycles_per_sample_256);
void ym_write(int port, uint8_t v, int32_t t);
uint8_t ym_status(int32_t t);
int ym_end_frame(int32_t t, int32_t frame_t, const int16_t **out);
void ym_write_now(int port, uint8_t v);
int32_t ym_sample(void);
#endif
