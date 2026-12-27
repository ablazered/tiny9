/* The notices text of a cart (license, author, source), shown as pages before the game starts. */
#ifndef NOTES_H
#define NOTES_H
#include <stdint.h>
enum { NT_ROWS = 13, NT_LINE_MAX = 63 };
void nt_set(const char *text, int len);   /* text: lines separated by '\n' and wrapped by the build. len 0 means no text. */
int nt_open(void);
void nt_update(const uint8_t *nav);       /* nav: LEFT, RIGHT, UP, DOWN and A presses in this frame. UP and DOWN turn the page. A closes the pages. */
int nt_changed(void);                     /* Returns 1 once after a page change. */
int nt_first_page(void);                 /* Returns 1 on the short first page when more pages follow. */
int nt_row(int r, char *buf);             /* Copies row r of the current page into buf (NT_LINE_MAX + 1 bytes). Returns 0 past the end. */
#endif
