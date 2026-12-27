/* The notices text of a cart (license, author, source), shown as pages before the game starts. */
#ifndef GB_NOTES_H
#define GB_NOTES_H
#include <stdint.h>
enum { GN_ROWS = 13, GN_LINE_MAX = 63 };
void gn_set(const char *text, int len);   /* Lines are separated by '\n' and wrapped by the build. len 0 means no text. */
int gn_open(void);
void gn_update(const uint8_t *nav);       /* nav holds the LEFT, RIGHT, UP, DOWN and A presses of this frame. UP and DOWN turn the page, A closes. */
int gn_changed(void);                     /* Returns 1 only once after each page change. */
int gn_first_page(void);                 /* Returns 1 on the short first page when more pages follow. */
int gn_row(int r, char *buf);             /* Copies row r of the current page into buf (GN_LINE_MAX + 1 bytes). Returns 0 when r is past the end. */
#endif
