#ifndef SEGA_SAVE_H
#define SEGA_SAVE_H
void sv_open(void);      /* Call after sg_load. Loads the battery RAM of the last session into the emulated machine. */
void sv_flush(void);     /* Passes the RAM changes since the last call to the engine. The program calls sv_flush once a second. */
#endif
