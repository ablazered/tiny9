#ifndef IMGIO_H
#define IMGIO_H
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include "tinyk.h"

typedef struct { int w, h; uint8_t *gray, *alpha; } Pic;    /* gray and alpha hold w * h bytes each. Gray 0 is black and alpha 255 is opaque. */
static inline void pic_free(Pic *p) { free(p->gray); free(p->alpha); p->gray = p->alpha = NULL; }
int png_read_gray(const uint8_t *d, size_t n, Pic *pic, char *err, size_t errn);      /* Returns 0 on success, else -1 with a message in err. */
int jpeg_read_gray(const uint8_t *d, size_t n, Pic *pic, char *err, size_t errn);
int pic_load(const char *path, Pic *pic, char *err, size_t errn);                     /* PNG or baseline JPEG, detected by the first bytes. Returns 0 on success, 2 for an unreadable file, 1 for a decode failure (message in err). */
void png_encode_gray(Buf *out, const uint8_t *gray, int w, int h);
#endif
