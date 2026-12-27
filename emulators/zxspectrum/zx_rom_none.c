/* Empty stand-in ROM for a build that cannot fetch the ROM (no network). Carts are refused with "no ROM in this build". */
#include <stdint.h>
const uint8_t *const zx_rom = 0;
const char zx_rom_notes[] = "";
const int zx_rom_notes_len = 0;
