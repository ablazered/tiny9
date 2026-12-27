/* The NES machine is PeakRacing/nes, fetched at build: core.json, nes_core.c. */
#ifndef NES_CORE_H
#define NES_CORE_H
#include <stdint.h>

enum { NC_W = 256, NC_H = 240, NC_ROM_MAX = 1 << 20, NC_SRAM = 8192, NC_HEADER = 16 };
enum { NC_RIGHT = 1, NC_LEFT = 2, NC_UP = 4, NC_DOWN = 8, NC_A = 16, NC_B = 32, NC_SELECT = 64, NC_START = 128 };

int nc_load(const uint8_t *rom, uint32_t len);    /* Returns 0, or -1 for a rejected ROM (error text in nc_error()). The ROM must stay in memory because the machine reads it from there. */
const char *nc_error(void);
void nc_frame(uint8_t pad, int draw);
const uint8_t *nc_pixels(void);                   /* Picture of the last drawn frame: NC_H rows of NC_W bytes. 0 is the backdrop, other values are the NES color number plus 1 (1..64). */
int nc_backdrop(void);                            /* NES color number (0..63) of the backdrop color (palette RAM $3F00). */
int nc_fps(void);
int nc_mapper(void);
uint8_t *nc_sram(uint32_t *size);                 /* Cartridge battery RAM ($6000-$7FFF, NC_SRAM bytes), valid until the next load. Returns 0 and size 0 for a cartridge without it. */
int nc_dirty(void);                               /* Nonzero if the cartridge wrote to the battery RAM since the last call. A write of the same value counts. */
const uint8_t *nc_ram(void);
uint32_t nc_id(void);                             /* CRC-32 of the ROM data (PRG and CHR), computed at load. It identifies the game in the save area. */

void nn_sound(const uint8_t *u8, int n);          /* Called by the machine with the sound of one frame: n unsigned 8-bit samples at 44100 Hz (nes_sound.c). */
void nn_sound_reset(void);
#endif
