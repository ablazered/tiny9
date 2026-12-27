#ifndef NGP_PROG_H
#define NGP_PROG_H
#include <stdint.h>
#include "ngp.h"
enum { NP_HDR = 16, NP_NOTES_MAX = 4096 };
uint8_t *np_buffer(int len);             /* Returns 0 when len is too large. */
void np_file(void);                      /* The next np_start receives an unmodified ROM file from the user. */
int np_start(int len);                   /* Returns 0, or -1 with the message in np_error(). Without an np_buffer call, np_start reads a ranged cart with data_read. */
const char *np_error(void);
int np_loaded(void);
int np_notes_open(void);
/* buttons: held state of LEFT RIGHT UP DOWN A B X Y START SELECT. nav: LEFT RIGHT UP DOWN A pressed in this frame. */
void np_update(const uint8_t *buttons, const uint8_t *nav);
void np_draw(void);
void scr_open(void);
int scr_picture(void);                   /* Returns 0 when the picture is unchanged. */
void scr_draw(int threshold_default);
void snd_reset(void);
void snd_frame(void);
void save_open(uint32_t id);             /* Call after ng_load. Finds the data that the game wrote to its cartridge in the last session. */
int save_restore(void);                  /* Restores a part of the saved data. Returns 1 when all data is restored, or 0 when another call is needed. */
void save_flush(void);
#endif
