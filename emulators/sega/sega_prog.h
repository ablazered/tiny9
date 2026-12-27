#ifndef SEGA_PROG_H
#define SEGA_PROG_H
#include <stdint.h>
#include "sega.h"
enum { SP_HDR = 16, SP_NOTES_MAX = 4096, SP_BODY_MAX = SG_ROM_MAX + 512 + SP_HDR + SP_NOTES_MAX };
uint8_t *sp_buffer(int len);             /* the buffer for a body of len bytes, 0 when too large */
int sp_start(int len);                   /* Returns 0, or -1 with the message in sp_error(). A ranged cart (no sp_buffer call) is read here with data_read. */
int sp_file(int kind);                   /* The next sp_start gets a user's ROM file unchanged. kind is the machine. Returns 0, or -1 for an unknown kind. */
const char *sp_error(void);
int sp_loaded(void);
int sp_notes_open(void);
/* buttons: 10 held states (LEFT RIGHT UP DOWN A B X Y START SELECT). nav: LEFT RIGHT UP DOWN A pressed in this frame. */
void sp_update(const uint8_t *buttons, const uint8_t *nav);
void sp_draw(void);
void sp_sound_reset(int fps);
void sp_sound(void);                     /* Call after every frame to handle its samples. */
void sp_pump(void);                      /* Moves waiting samples into the engine's ring buffer. Call as often as possible. */
#endif
