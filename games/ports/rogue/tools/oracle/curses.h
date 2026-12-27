/* Curses stub with a character screen that inch can read. All other features do nothing. */
#ifndef STUB_CURSES_H
#define STUB_CURSES_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
typedef struct { int cy, cx; int h, w; int so; unsigned char ch[24 * 80]; } WINDOW;
extern WINDOW *stdscr, *curscr;
extern int LINES, COLS;
#define A_CHARTEXT 0xff
#define TRUE 1
#define FALSE 0
#ifndef bool
#define bool char
#endif
int wmove(WINDOW *w, int y, int x);
int waddch(WINDOW *w, int c);
int waddstr(WINDOW *w, const char *s);
int wprintw(WINDOW *w, const char *f, ...);
int mvwprintw(WINDOW *w, int y, int x, const char *f, ...);
int winch(WINDOW *w);
#define move(y, x) wmove(stdscr, y, x)
#define addch(c) waddch(stdscr, c)
#define mvaddch(y, x, c) (wmove(stdscr, y, x), waddch(stdscr, c))
#define mvwaddch(w, y, x, c) (wmove(w, y, x), waddch(w, c))
#define addstr(s) waddstr(stdscr, s)
#define mvaddstr(y, x, s) (wmove(stdscr, y, x), waddstr(stdscr, s))
#define mvwaddstr(w, y, x, s) (wmove(w, y, x), waddstr(w, s))
int printw(const char *f, ...);
int mvprintw(int y, int x, const char *f, ...);
#define inch() winch(stdscr)
#define mvinch(y, x) (wmove(stdscr, y, x), winch(stdscr))
#define mvwinch(w, y, x) (wmove(w, y, x), winch(w))
#define getyx(w, y, x) ((y) = (w)->cy, (x) = (w)->cx)
#define refresh() 0
#define wrefresh(w) 0
#define touchwin(w) 0
#define clearok(w, f) 0
#define leaveok(w, f) 0
#define idlok(w, f) 0
#define standout() 0
#define standend() 0
#define wstandout(w) 0
#define wstandend(w) 0
int clear(void); int wclear(WINDOW *w); int clrtoeol(void); int wclrtoeol(WINDOW *w); int werase(WINDOW *w);
#define erase() werase(stdscr)
WINDOW *newwin(int h, int w, int y, int x);
#define delwin(w) 0
#define subwin(p, h, w, y, x) (p)
#define mvwin(w, y, x) 0
#define overwrite(a, b) 0
#define flushinp() 0
#define endwin() 0
#define isendwin() 0
#define mvcur(a, b, c, d) 0
#define initscr() 0
#define raw() 0
#define noecho() 0
#define keypad(w, f) 0
#define baudrate() 38400
#define erasechar() 8
#define killchar() 21
#define wgetnstr(w, b, n) 0
char *unctrl(int c);
#endif
