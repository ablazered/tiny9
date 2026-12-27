#ifndef NES_PROG_H
#define NES_PROG_H
#include <stdint.h>
#include "nes_core.h"
enum { NP_HDR = 16, NP_NOTES_MAX = 4096, NP_CORE_NOTES_MAX = 16384, NP_BODY_MAX = NC_ROM_MAX + NP_HDR + NP_NOTES_MAX };
uint8_t *np_buffer(int len);              /* the buffer for a body of len bytes, 0 when too large */
int np_start(int len);                    /* Returns 0, or -1 with np_error(). A ranged cart (np_buffer was not called) is read with data_read in this call. */
void np_file(void);                       /* The next np_start gets an unmodified .nes ROM file from the user (the host called cart_file), with no header and no added notices. */
const char *np_error(void);
int np_loaded(void);
int np_notes_open(void);
/* buttons: held state of the 10 console buttons (LEFT RIGHT UP DOWN A B X Y START SELECT). nav: LEFT RIGHT UP DOWN A pressed this frame. */
void np_update(const uint8_t *buttons, const uint8_t *nav);
void np_draw(void);
#endif
