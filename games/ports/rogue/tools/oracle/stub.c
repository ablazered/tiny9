#include "curses.h"
int wclrtoeol(WINDOW *w);
static WINDOW s0, s1; WINDOW *stdscr = &s0, *curscr = &s1; int LINES = 24, COLS = 80;
int wmove(WINDOW *w, int y, int x) { w->cy = y; w->cx = x; return 0; }
int waddch(WINDOW *w, int c) {
    if (c == '\n') { wclrtoeol(w); w->cy++; w->cx = 0; return 0; }
    if (c == '\r') { w->cx = 0; return 0; }
    if (c == '\b') { if (w->cx > 0) w->cx--; return 0; }
    if (w->cx >= 80) { w->cx = 0; w->cy++; } if (w->cy >= 0 && w->cy < 24 && w->cx >= 0 && w->cx < 80) w->ch[w->cy * 80 + w->cx] = (unsigned char)c; w->cx++; if (w->cx >= 80) { w->cx = 0; w->cy++; } return 0; }
int waddstr(WINDOW *w, const char *s) { while (*s) waddch(w, (unsigned char)*s++); return 0; }
int winch(WINDOW *w) { if (w->cy >= 0 && w->cy < 24 && w->cx >= 0 && w->cx < 80) return w->ch[w->cy * 80 + w->cx]; return ' '; }
int wprintw(WINDOW *w, const char *f, ...) { char b[1024]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return waddstr(w, b); }
int mvwprintw(WINDOW *w, int y, int x, const char *f, ...) { char b[1024]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); wmove(w, y, x); return waddstr(w, b); }
int printw(const char *f, ...) { char b[1024]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return waddstr(stdscr, b); }
int mvprintw(int y, int x, const char *f, ...) { char b[1024]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); wmove(stdscr, y, x); return waddstr(stdscr, b); }
int wclear(WINDOW *w) { memset(w->ch, ' ', sizeof w->ch); w->cx = w->cy = 0; return 0; }
int werase(WINDOW *w) { return wclear(w); }
int clear(void) { return wclear(stdscr); }
int wclrtoeol(WINDOW *w) { for (int x = w->cx; x < 80; x++) w->ch[w->cy * 80 + x] = ' '; return 0; }
int clrtoeol(void) { return wclrtoeol(stdscr); }
WINDOW *newwin(int h, int w, int y, int x) { WINDOW *n = calloc(1, sizeof *n); memset(n->ch, ' ', sizeof n->ch); return n; }
char *unctrl(int c) { static char b[4]; c &= 255; if (c < 32) { b[0] = '^'; b[1] = c + 64; b[2] = 0; } else if (c == 127) { b[0] = '^'; b[1] = '?'; b[2] = 0; } else { b[0] = c; b[1] = 0; } return b; }
