/* SPDX-License-Identifier: GPL-2.0-or-later */
/* PCM stubs for the x86 reference build. The PCM ring always reads as empty, so that the cart's sound modules run in this build. */
#include <stdint.h>
int pcm_free(void) { return 1024; }
int pcm_push(const void *s, int n) { (void)s; return n / 2; }
#include <string.h>
static unsigned char area[65536];
int save_get(int off, void *o, int n) { if (off < 0 || off + n > 65536) return -1; memcpy(o, area + off, (size_t)n); return 0; }
int save_put(int off, const void *s, int n) { if (off < 0 || off + n > 65536) return -1; memcpy(area + off, s, (size_t)n); return 0; }
int tc_i_kbd_open(const char *p, int pl, const char *d, int dl, int m, int f) { (void)p; (void)pl; (void)d; (void)dl; (void)m; (void)f; return -1; }
int kbd(void *d, int n) { (void)d; (void)n; return -1; }
