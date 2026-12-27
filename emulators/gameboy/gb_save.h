#ifndef GB_SAVE_H
#define GB_SAVE_H
#include <stdint.h>
void gs_open(const uint8_t *rom, uint32_t rom_len);   /* Call after gbc_load. Finds or creates the save slot of the cartridge and loads its RAM. Writes nothing. */
void gs_flush(void);                                  /* Call once a second. Saves the RAM and the clock if the cartridge changed them since the last call. */
#endif
