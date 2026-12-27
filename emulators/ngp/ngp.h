/* Neo Geo Pocket Color emulator. */
#ifndef NGP_H
#define NGP_H
#include <stdint.h>
#include "tlcs.h"

enum { NG_W = 160, NG_H = 152, NG_LINES = 199, NG_LINE = 515, NG_FRAME = NG_LINES * NG_LINE };      /* NG_LINE and NG_FRAME are in cycles of the main processor. */
enum { NG_UP = 1, NG_DOWN = 2, NG_LEFT = 4, NG_RIGHT = 8, NG_A = 16, NG_B = 32, NG_OPTION = 64 };
enum { NG_CHIP = 1 << 21, NG_ROM_MAX = 2 * NG_CHIP, NG_SECTOR = 1 << 13 };

int ng_load(uint32_t at, uint32_t rom_len);         /* The ROM is in ng_rom_buffer from byte `at` (at most NG_CHIP) or is read with ng_rom_read. Returns 0, or -1 with ng_error() set. */
int ng_boot(void);                                  /* Call after ng_load. Each call runs a frame of the BIOS startup. Returns 1 when the game has started, 0 to be called again. */
const char *ng_error(void);
void ng_frame(uint8_t pad, int draw);
extern uint8_t ng_io[256], ng_ram[PAGE + 16];          /* Memory at 0x0000 and 0x4000. The part from 0x7000 is shared with the Z80. */
extern const uint8_t ng_bios[1 << 16];
void ng_use_bios(const uint8_t *b);                 /* Call before ng_load. The default is ng_bios. */
int ng_sound(const int16_t **s);

uint8_t *ng_rom_buffer(void);                       /* The buffer size is NG_CHIP + 8 KB. */
int ng_rom_read(uint32_t at, uint8_t *to, int n);   /* Provided by the host. Reads bytes of a ROM that is larger than the buffer. Returns 0 on success. */
int flash_open(uint32_t at, uint32_t rom_len);
uint8_t flash_rd(uint32_t a);
void flash_wr(uint32_t a, uint8_t v);
const uint8_t *flash_page(uint32_t page);
uint8_t flash_size_code(int chip);                  /* The BIOS size code of a chip: 0 none, 1: 4 Mbit, 2: 8 Mbit, 3: 16 Mbit. */
void flash_hint(unsigned block);                    /* A game erases block number `block` through the BIOS. The number determines the size of the chip. */
int flash_has(int n);
const uint8_t *flash_sector(int n);                 /* The pointer is valid until the next call. */
void flash_restore(int n, const uint8_t *data);     /* If data is 0, the sector is erased. */
extern uint8_t flash_changed[NG_ROM_MAX / NG_SECTOR];       /* sectors that differ from the file */
extern uint8_t flash_dirty;

void vid_reset(void);
uint8_t vid_rd(uint32_t a);
void vid_wr(uint32_t a, uint8_t v);
void vid_latch(void);                               /* Called at the start of a line. Latches the registers that are held for the whole line. */
void vid_line(int y);                               /* Call at the end of a line. */
extern uint16_t *ng_colors;                        /* Output buffer for the colors of the picture, NG_W per line, RGB565. 0: no color output. */
extern uint8_t ng_recolored;                       /* Set when a color changes. The reader clears the flag. */
void vid_line_colors(int y);                        /* Call before vid_line if ng_colors is set. */
extern uint8_t vid[PAGE];                           /* Video memory at 0x8000. */
extern uint8_t ng_picture[(NG_H + 2) * NG_W];       /* Luminance 0..127, plus 128 for a sprite. There is a black line above the picture and one below it. */
#define ng_pixels (ng_picture + NG_W)
extern uint32_t ng_changed[NG_H][2];                /* The changed 4-pixel groups of each line, 20 bits per word, the left group first. The reader clears the bits. */

/* t: Z80 cycles since the start of the frame */
enum { PSG_OUT_MAX = 1024 };
void psg_reset(void);
void psg_rate(int32_t step);                        /* The length of an output sample in Z80 cycles times 256. */
void psg_write(int right, uint8_t v, int32_t t);
void psg_dac(int right, uint8_t v, int32_t t);
int psg_end_frame(int32_t t, int32_t frame_t, const int16_t **out);
#endif
