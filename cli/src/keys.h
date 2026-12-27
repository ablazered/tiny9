#ifndef T9_KEYS_H
#define T9_KEYS_H
#include <stddef.h>
#include <stdint.h>
enum { COVERED = (int)0x80000000 };                                          /* Set in the mask of a frame that a script entry covers. Other frames may be filled with random input. */
/* Script records answering the system keyboard: `F text:ABC`, `F done`, `F cancel`. F is tc_frame() while the keyboard is open. */
enum { KBD_REC_TEXT, KBD_REC_DONE, KBD_REC_CANCEL, KBD_REC_MAX = 32, KBD_REC_TEXT_MAX = 200 };
typedef struct { int frame, kind; char text[KBD_REC_TEXT_MAX]; } KbdRec;
typedef struct { KbdRec rec[KBD_REC_MAX]; int n; } KbdScript;
int input_parse_kbd(const char *text, uint32_t *masks, int frames, KbdScript *kbd, char *err, size_t errn);   /* ORs the button entries into masks[0..frames-1] and adds the keyboard records to kbd. Returns 0, or -1 with the reason in err. */
int input_parse(const char *text, uint32_t *masks, int frames, char *err, size_t errn);   /* Same as input_parse_kbd, for a host with no keyboard to answer: a keyboard record is an error. */
const char *input_help(void);
int input_buttons(const char *s, uint32_t *mask, char *err, size_t errn);   /* Parses a string such as "right+a" into mask. Returns 0, or -1 with the reason in err. */
#endif
