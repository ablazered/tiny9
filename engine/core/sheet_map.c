#include <stdlib.h>
#include <string.h>
#include "arena.h"
#include "sheet.h"

typedef struct { int w, h, wrap; uint16_t mask; uint16_t *cell; } tmap;
static tmap maps[TC_MAPS];
static int cur;

static int make(int i, int w, int h) {
    if (w < 1 || h < 1 || w > TC_SHEET_MAX_SIDE || h > TC_SHEET_MAX_SIDE || (long)w * h > TC_MAP_MAX_CELLS) return SHEET_BAD_ARGS;
    const size_t cost = (size_t)w * (size_t)h * sizeof(uint16_t);
    if (!tc_arena_charge(cost)) return SHEET_NO_MEMORY;
    uint16_t *c = calloc((size_t)w * (size_t)h, sizeof *c);
    if (!c) { tc_arena_uncharge(cost); return SHEET_NO_MEMORY; }
    if (maps[i].cell) tc_arena_uncharge((size_t)maps[i].w * (size_t)maps[i].h * sizeof(uint16_t));
    free(maps[i].cell);
    maps[i].cell = c; maps[i].w = w; maps[i].h = h; maps[i].mask = 0xFFFF; maps[i].wrap = 0;
    cur = i;
    return SHEET_OK;
}

static tmap *current(void) {
    if (!maps[cur].cell && make(cur, 128, 32) != SHEET_OK) return NULL;
    return &maps[cur];
}

void tc_map_reset(void) {
    for (int i = 0; i < TC_MAPS; i++) {
        if (maps[i].cell) tc_arena_uncharge((size_t)maps[i].w * (size_t)maps[i].h * sizeof(uint16_t));
        free(maps[i].cell); maps[i].cell = NULL;
    }
    cur = 0;
}

int tc_map_select(int i) {
    if (i < 0 || i >= TC_MAPS) return SHEET_BAD_ARGS;
    cur = i;
    return current() ? SHEET_OK : SHEET_NO_MEMORY;
}

int tc_map_size(int w, int h) { return make(cur, w, h); }

int tc_map_load(int i, const uint8_t *src, size_t len, int w, int h) {
    if (i < 0 || i >= TC_MAPS) return SHEET_BAD_ARGS;
    int r = make(i, w, h);
    if (r != SHEET_OK) return r;
    size_t n = len / 2 < (size_t)w * (size_t)h ? len / 2 : (size_t)w * (size_t)h;
    for (size_t k = 0; k < n; k++) maps[i].cell[k] = (uint16_t)(src[2 * k] | src[2 * k + 1] << 8);
    return SHEET_OK;
}

void tc_map_set_mask(int mask) { tmap *m = current(); if (m) m->mask = (uint16_t)mask; }
int tc_map_mask(void) { tmap *m = current(); return m ? m->mask : 0xFFFF; }
void tc_map_set_wrap(int bits) { tmap *m = current(); if (m) m->wrap = bits & 3; }
int tc_map_wrap(void) { tmap *m = current(); return m ? m->wrap : 0; }

static int ring(int v, int n) { return (v % n + n) % n; }
static void fold(const tmap *m, int *x, int *y) { if (m->wrap & 1) *x = ring(*x, m->w); if (m->wrap & 2) *y = ring(*y, m->h); }

int tc_map_get(int x, int y) {
    tmap *m = current();
    if (m) fold(m, &x, &y);
    return m && x >= 0 && y >= 0 && x < m->w && y < m->h ? m->cell[(size_t)y * (size_t)m->w + (size_t)x] : 0;
}

void tc_map_set(int x, int y, int n) {
    tmap *m = current();
    if (m) fold(m, &x, &y);
    if (m && x >= 0 && y >= 0 && x < m->w && y < m->h) m->cell[(size_t)y * (size_t)m->w + (size_t)x] = (uint16_t)n;
}

void tc_map_dims(int *w, int *h) {
    tmap *m = current();
    *w = m ? m->w : 0;
    *h = m ? m->h : 0;
}

const uint16_t *tc_map_cells(void) { tmap *m = current(); return m ? m->cell : NULL; }
