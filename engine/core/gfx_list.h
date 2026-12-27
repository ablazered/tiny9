#ifndef TC_GFX_LIST_H
#define TC_GFX_LIST_H
#include <stdint.h>
#include "algo.h"

/* A drawlist record holds the arguments of the single draw call: x,y (pset), x0,y0,x1,y1 (line, rect, rectfill) or x,y,r (circ, circfill). */
enum { TC_DLIST_PSET, TC_DLIST_LINE, TC_DLIST_RECT, TC_DLIST_RECTFILL, TC_DLIST_CIRC, TC_DLIST_CIRCFILL, TC_DLIST_KINDS };

/* Record floats: kind,color,pattern,flags,x0,y0..x3,y3. Pset uses x0,y0. Circle adds radius x1. Oval box: x0..y1. Triangle: x0..y2. Quad: all. */
enum { TC_SHAPE_PSET = TC_DLIST_PSET, TC_SHAPE_LINE = TC_DLIST_LINE, TC_SHAPE_RECT = TC_DLIST_RECT, TC_SHAPE_RECTFILL = TC_DLIST_RECTFILL, TC_SHAPE_CIRC = TC_DLIST_CIRC, TC_SHAPE_CIRCFILL = TC_DLIST_CIRCFILL,
       TC_SHAPE_OVALFILL, TC_SHAPE_TRI, TC_SHAPE_TRIFILL, TC_SHAPE_QUADFILL, TC_SHAPE_KINDS };
enum { TC_SHAPE_FIELDS = 12, TC_SHAPE_OUTLINE = 1, TC_SHAPE_PAPER = 2, TC_SHAPE_HALO = 4 };

int tc_dlist_width(int kind);
/* Returns records drawn, or -1 (bad kind or small stride). color -1 means pen color. The pen does not change. Line dash: on+off*256, 0=solid. */
int tc_dlist_draw(int kind, const tc_view *list, uint32_t n, uint32_t stride, int color, int dash);
/* Returns the number of records drawn (cut to what fits). An unknown kind in any record returns -1 and draws nothing. */
int tc_dlist_shapes(const tc_view *list, uint32_t n);
#endif
