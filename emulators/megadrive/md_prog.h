#ifndef MD_PROG_H
#define MD_PROG_H
#include <stdint.h>
#include "md.h"
enum { MP_HDR = 16, MP_NOTES_MAX = 4096, MP_CORE_NOTES_MAX = 8192 };
uint8_t *mp_buffer(int len);             /* Returns a buffer for a body of len bytes, or 0 when len is too large. */
int mp_start(int len);                   /* Returns 0, or -1 with the message in mp_error(). A ranged cart (without an mp_buffer call) is read here with data_read. */
int mp_file(int kind);                   /* The next mp_start takes an unchanged ROM file. kind: 0 md, 1 gen, 2 bin, 3 smd. Returns 0, or -1 for an unknown kind. */
const char *mp_error(void);
int mp_loaded(void);
int mp_notes_open(void);
/* buttons: held state of LEFT, RIGHT, UP, DOWN, A, B, X, Y, START, SELECT. nav: LEFT, RIGHT, UP, DOWN, A pressed in this frame. */
void mp_update(const uint8_t *buttons, const uint8_t *nav);
void mp_draw(void);
void sp_sound_reset(int fps);
void sp_sound(void);                     /* Makes the samples of a frame. Call after every frame. */
void sp_pump(void);                      /* Moves pending samples into the engine's ring buffer. Call whenever there is time. */
void ms_open(void);
void ms_picture(void);                   /* Call after a frame that produces a picture. */
void ms_draw(int threshold_default);
#endif
