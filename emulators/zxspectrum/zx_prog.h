#ifndef ZX_PROG_H
#define ZX_PROG_H
#include "zx.h"

/* Data cart body: a 16-byte header, the file (.tap, .sna or .z80) and the notices text, no ROM. A user's file (zp_file) has no header or notices. */
enum { ZP_HDR = 16, ZP_FILE_MAX = 120000, ZP_NOTES_MAX = 4096, ZP_ROM_NOTES_MAX = 1024, ZP_BODY_MAX = ZP_HDR + ZP_FILE_MAX + ZP_NOTES_MAX };
enum { ZP_TAP = 0, ZP_SNA = 1, ZP_Z80 = 2 };
/* Header: [0] version 2, [1] kind, [2] bit 0: type LOAD "" (tape), [3] 0, [4..12] key codes L R U D A B X Y START (255: none), [13] 0, [14..15] notices length LE */

void zp_set_rom(const uint8_t *rom, const char *notes, int notes_len);   /* The program's ROM (ZX_ROM_SIZE bytes, or 0 for none: a cart is then refused) and the ROM notices (shown before the cart notices). */
void zp_file(int kind);             /* The next body is an unmodified user file of this kind (ZP_TAP, ZP_SNA, ZP_Z80). */
uint8_t *zp_buffer(int len);        /* Buffer where the host puts the body. 0 when len is too large. */
int zp_start(int len);              /* 0 ok, -1 bad body */
void zp_update(const uint8_t *buttons, const uint8_t *nav, int osk_toggle);
int zp_draw_now(void);            /* Called when the host is about to draw. 0: skip this draw (frame skip, or the machine is late). */
const uint8_t *zp_sound(int *edges);
const char *zp_error(void);
int zp_loaded(void);
int zp_notes_open(void);            /* The machine does not run while the notices pages are shown. */
#endif
