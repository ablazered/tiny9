/* The machine is Peanut-GB, fetched at build (core.json, gb_core.c). */
#ifndef GB_CORE_H
#define GB_CORE_H
#include <stdint.h>

enum { GB_W = 160, GB_H = 144, GB_ROW = 20, GB_PIC_ROW = GB_W / 4, GB_ROM_MAX = 1 << 20 };
enum { GB_RIGHT = 1, GB_LEFT = 2, GB_UP = 4, GB_DOWN = 8, GB_A = 16, GB_B = 32, GB_SELECT = 64, GB_START = 128 };

int gbc_load(const uint8_t *rom, uint32_t len);   /* Returns 0, or -1 when the machine rejects the ROM. The ROM must stay in memory because the machine reads it from there. */
void gbc_frame(uint8_t joy, int draw);            /* With draw 0, the lines of the frame are not rendered or delivered to gb_line. */
uint8_t *gbc_sram(uint32_t *size);                /* Cartridge RAM, valid until the next load. The result and size are 0 when the cartridge has no RAM. */
int gbc_dirty(void);                              /* Nonzero when the cartridge wrote its RAM since the last call. A write of an unchanged value also counts. */
uint8_t *gbc_rtc(void);                           /* The 5 clock registers of an MBC3 cartridge (s, m, h, days low, days high), 0 for other cartridges. */
const uint8_t *gbc_serial(int *n);                /* The last 256 bytes that the cartridge sent on the serial line. Test ROMs report their results there. */

void gb_line(int y, const uint8_t *shade);        /* Called by the machine once per line with 160 shades, 0 (lightest) to 3 (darkest). */
const uint8_t *gb_screen(void);                   /* The delivered picture: 144 rows of GB_PIC_ROW bytes, 2 bits per pixel (the shade), with the first pixel in the high bits. */
const uint8_t *gb_palette(void);                  /* 4 entries of 0x00RRGGBB (little-endian), from white to black. */
#endif
