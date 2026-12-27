#ifndef TC_COVER_H
#define TC_COVER_H
#include "store.h"

/* Loads the cover of e into sheet slot and selects the slot. w=h=0: stored size. One of them 0: keeps proportions. Returns w<<16|h, 0 on failure. */
int tc_cover_load(const tc_store_entry *e, int slot, int w, int h);
#endif
