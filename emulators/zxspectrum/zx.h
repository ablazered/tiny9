#ifndef ZX_H
#define ZX_H
#include "../common/z80.h"

#define ZX_FRAME_T 69888
#define ZX_SCR_W 256
#define ZX_SCR_H 192
#define ZX_ROM_SIZE 16384

typedef struct {
    uint8_t mem[65536];
    uint8_t keys[8];                /* half rows 0xFE..0x7F: bit set = key pressed */
    uint8_t kemp;                   /* Kempston joystick bits: 0 right, 1 left, 2 down, 3 up, 4 fire */
    uint8_t border, ear_out, ear_in;
    uint8_t scr_dirty, flash;
    uint16_t edges;
    uint32_t edge_t[256];           /* frame T-state counts of the beeper changes since zx_begin_slice */
    uint32_t frames;
} zx_t;
extern zx_t zx;

void zx_init(const uint8_t *rom, int fast);   /* rom is 16 KB. fast skips the ROM's RAM test. */
void zx_run(int tstates);
void zx_begin_slice(void);
int zx_beeper_hz(void);             /* mean pitch of the EAR changes in the last slice, 0 for a silent slice */

void zx_tape_set(const uint8_t *tap, uint32_t len);
int zx_tape_trap(void);             /* Call with PC = 0x0556. Returns 1 after loading a block and setting PC to the return address. */
int zx_tape_left(void);

/* Snapshots: .sna (48K) and .z80 v1/v2/v3 (48K). Return 0 on success, -1 otherwise. */
int zx_load_sna(const uint8_t *p, uint32_t len);
int zx_load_z80(const uint8_t *p, uint32_t len);

/* screen: 256x192 palette indices, 4 bits a pixel (128 bytes per row, the first pixel in the high bits): bits 0-2 the Spectrum color, bit 3 set where the pixel is the console's ink
 * in the threshold mode. zx_pal: the 16 entries for blit_pal. */
extern uint8_t zx_fb[ZX_SCR_H * ZX_SCR_W / 2];
extern const uint8_t zx_pal[16 * 4];
void zx_render(int colors);                         /* zx_fb holds indices into zx_pal, or into zx_colors when colors is set */
extern const uint8_t zx_colors[16 * 4];
#endif
