/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Declarations that Chocolate Doom 3.1.0's i_oplmusic.c and midifile.c need from its own headers (doomtype.h, i_sound.h, i_system.h, m_misc.h of 3.1.0) and doomgeneric lacks. Included with -include before both files. */
#ifndef OPL_COMPAT_H
#define OPL_COMPAT_H
#include <stdlib.h>
#include <stdio.h>
#define PACKED_STRUCT(...) struct __VA_ARGS__ __attribute__((packed))
typedef enum { opl_doom1_1_666, opl_doom2_1_666, opl_doom_1_9 } opl_driver_ver_t;   /* From i_sound.h of Chocolate Doom 3.1.0: the DMX version to emulate. */
static inline void *I_Realloc(void *p, size_t n) { void *r = realloc(p, n); if (!r && n) abort(); return r; }
#define SDL_SwapBE16(x) __builtin_bswap16(x)   /* i_swap.h of Chocolate Doom 3.1.0 takes these from SDL. */
#define SDL_SwapBE32(x) __builtin_bswap32(x)
static inline FILE *M_fopen(const char *f, const char *m) { return fopen(f, m); }
static inline int M_remove(const char *p) { return remove(p); }
#endif
