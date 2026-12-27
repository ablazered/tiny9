/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The sound of the port: Doom's sound effects (doom_sfx.c) and the music of Chocolate Doom's OPL driver on the DOSBox OPL emulator (doom_opl.c), mixed into the engine's PCM ring. */
#ifndef DOOM_AUDIO_H
#define DOOM_AUDIO_H
#include <stdint.h>

void da_sfx_update(void);                       /* Refills the PCM ring to 40 ms. Call once per update. */
void DG_PumpSound(void);
extern int da_drawing;
uint32_t da_played(void);                       /* Playback clock in samples: the samples of the ring, plus DRY samples for each underrun. */
void da_music_render(int32_t *out, int n);
void da_opl_tables(void);                       /* Builds the emulator's tables. Call once before the start, in a separate update. */

#endif
