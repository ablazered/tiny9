#ifndef GB_SOUND_H
#define GB_SOUND_H
#include "gb_apu.h"
void gb_sound_reset(void);
void gb_sound_frame(void);           /* call after each gb_run_frame */
extern int gb_sound_mask;
extern int gb_sound_starts, gb_sound_mismatch;
int gb_sound_pitch_hz(int ch, const gb_chan_t *c);   /* Voice pitch in Hz: pulse 131072/(2048-x), wave 65536/(2048-x), noise 524288/(r*2^s), r = 0 counting as 1/2 (Pan Docs, Audio Registers). */
#endif
