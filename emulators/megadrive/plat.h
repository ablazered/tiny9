#ifndef MD_PLAT_H
#define MD_PLAT_H
#include "../sega/plat.h"
#ifdef __wasm__
static inline int p_clock(void) { return clock(); }
#else
static inline int p_clock(void) { return tc_clock(); }
#endif
#endif
