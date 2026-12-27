/* The license notices of a data cart, shown as pages before the game starts (up/down: change page, A: start). */
#ifndef ZX_NOTES_H
#define ZX_NOTES_H
#include <stdint.h>
void zn_set(const char *text, int len);   /* Lines are separated by '\n' and wrapped by the build. len 0: no notices. */
int zn_open(void);
void zn_update(const uint8_t *nav);       /* nav: LEFT RIGHT UP DOWN A pressed this frame */
enum { ZN_ROWS = 13, ZN_LINE_MAX = 63 };
int zn_changed(void);                     /* Returns 1 once after a page change. */
int zn_first_page(void);
int zn_row(int r, char *buf);             /* Writes the text of row r of the current page into buf (ZN_LINE_MAX + 1 bytes). Returns 0 for an empty row. */
#endif
