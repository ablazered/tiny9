#ifndef NGP_PLAT_H
#define NGP_PLAT_H
#include "../common/plat.h"
#ifdef __wasm__
static inline int p_width(void) { return width(); }
static inline int p_file_read(const char *name, int off, void *dst, int n) { return data_read(name, off, dst, n); }
static inline int p_height(void) { return height(); }
#else
enum { PCM_RATE = TC_SAMPLE_RATE };
static inline int p_width(void) { return tc_width(); }
static inline int p_file_read(const char *name, int off, void *dst, int n) { return tc_data_read(name, off, dst, n); }
static inline int p_height(void) { return tc_height(); }
#endif
#endif
