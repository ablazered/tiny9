/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include <stddef.h>
void *malloc(size_t n);
void *calloc(size_t n, size_t sz);
void *realloc(void *p, size_t n);
void free(void *p);
int atoi(const char *s);
long strtol(const char *s, char **end, int base);
unsigned long strtoul(const char *s, char **end, int base);
double atof(const char *s);
int abs(int x);
long labs(long x);
char *getenv(const char *n);
int system(const char *cmd);
void exit(int code);   /* exit returns to the caller. exit(0), from Quit in the menu, sets doom_quit, and no Doom code runs after that. */
_Noreturn void abort(void);
void qsort(void *b, size_t n, size_t sz, int (*cmp)(const void *, const void *));
#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
