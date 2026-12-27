#ifndef NES_SAVE_H
#define NES_SAVE_H
void nsv_open(void);     /* Call after nc_load. Finds or creates the save slot of the cartridge and loads the RAM from the slot. Writes nothing. */
void nsv_flush(void);    /* Passes changed cartridge RAM to the engine. The program layer calls this once a second. */
#endif
