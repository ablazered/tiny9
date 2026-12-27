#include "algo_cost.h"
#include "gfx_cost.h"
#include "gfx_list.h"
#include "p8.h"
#include "p8_c.h"
#include "tc.h"

enum { COORD_LIMIT = 1000000000 };

static int coord(const tc_view *v, uint32_t i) {            /* The limit keeps a box width from overflowing. */
    const int32_t x = tcv_get(v, i);
    return x > COORD_LIMIT ? COORD_LIMIT : x < -COORD_LIMIT ? -COORD_LIMIT : x;
}

static uint32_t record_extra(int kind) {
    switch (kind) {
    case TC_DLIST_LINE: return TC_ALGO_DLIST_LINE;
    case TC_DLIST_RECT: case TC_DLIST_RECTFILL: return TC_ALGO_DLIST_RECT;
    case TC_DLIST_PSET: case TC_DLIST_CIRC: case TC_DLIST_CIRCFILL: default: return 0;
    }
}

int tc_dlist_width(int kind) {
    static const uint8_t width[TC_DLIST_KINDS] = {2, 4, 4, 4, 3, 3};
    return kind >= 0 && kind < TC_DLIST_KINDS ? width[kind] : 0;
}

static void draw_record(int kind, const int *f, tc_dash *dash, int joint) {
    switch (kind) {
    case TC_DLIST_PSET: p8_c_psetc(f[0], f[1], p8_pen()); break;
    case TC_DLIST_LINE:
        if (!dash) { p8_c_line(f[0], f[1], f[2], f[3], 1); break; }
        p8_solid();
        dash->joint = joint;
        tc_line_dash(f[0], f[1], f[2], f[3], dash);
        break;
    case TC_DLIST_RECT: p8_c_rect(f[0], f[1], f[2], f[3]); break;
    case TC_DLIST_RECTFILL: p8_c_rectfill(f[0], f[1], f[2], f[3]); break;
    case TC_DLIST_CIRC: p8_c_circ(f[0], f[1], f[2]); break;
    default: p8_c_circfill(f[0], f[1], f[2]); break;
    }
}

int tc_dlist_draw(int kind, const tc_view *list, uint32_t n, uint32_t stride, int color, int dash_arg) {
    const int width = tc_dlist_width(kind);
    if (!width || stride < (uint32_t)width) return -1;
    const uint32_t fit = list->n >= (uint32_t)width ? (list->n - (uint32_t)width) / stride + 1 : 0;
    if (n > fit) n = fit;
    const int pen = p8_pen();
    if (color >= 0) p8_set_pen(color);
    const int on = dash_arg & 255, off = (dash_arg >> 8) & 255;
    tc_dash dash = {on, on + off, 0, 0};
    tc_dash *d = kind == TC_DLIST_LINE && off > 0 ? &dash : NULL;
    tc_algo_units(TC_ALGO_DLIST_CALL + (uint64_t)n * (TC_ALGO_DLIST_RECORD + record_extra(kind)));
    tc_chip_acc.pixels += TC_COST_DRAW_CALL;
    int f[4] = {0, 0, 0, 0}, last[2] = {0, 0};
    for (uint32_t k = 0; k < n; k++) {
        for (int j = 0; j < width; j++) f[j] = coord(list, k * stride + (uint32_t)j);
        draw_record(kind, f, d, k > 0 && f[0] == last[0] && f[1] == last[1]);
        last[0] = f[2]; last[1] = f[3];
    }
    p8_set_pen(pen);
    return (int)n;
}

static const uint8_t SHAPE_FILLED[TC_SHAPE_KINDS] = {0, 0, 0, 1, 0, 1, 1, 0, 1, 1};

static void shape_fill(int kind, const int *c) {
    switch (kind) {
    case TC_SHAPE_PSET: p8_c_psetc(c[0], c[1], p8_pen()); break;
    case TC_SHAPE_LINE: p8_c_line(c[0], c[1], c[2], c[3], 1); break;
    case TC_SHAPE_RECT: p8_c_rect(c[0], c[1], c[2], c[3]); break;
    case TC_SHAPE_RECTFILL: p8_c_rectfill(c[0], c[1], c[2], c[3]); break;
    case TC_SHAPE_CIRC: p8_c_circ(c[0], c[1], c[2]); break;
    case TC_SHAPE_CIRCFILL: p8_c_circfill(c[0], c[1], c[2]); break;
    case TC_SHAPE_OVALFILL: p8_oval_box(c[0], c[1], c[2], c[3], 1); break;
    case TC_SHAPE_TRI: p8_c_tri(c[0], c[1], c[2], c[3], c[4], c[5]); break;
    case TC_SHAPE_TRIFILL: p8_c_trifill(c[0], c[1], c[2], c[3], c[4], c[5]); break;
    default: { const int32_t q[8] = {c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7]}; p8_dither(); tc_polyfill(q, 4); break; }
    }
}

static void shape_outline(int kind, const int *c) {
    switch (kind) {
    case TC_SHAPE_RECTFILL: p8_c_rect(c[0], c[1], c[2], c[3]); break;
    case TC_SHAPE_CIRCFILL: p8_c_circ(c[0], c[1], c[2]); break;
    case TC_SHAPE_OVALFILL: p8_oval_box(c[0], c[1], c[2], c[3], 0); break;
    case TC_SHAPE_TRIFILL: p8_c_tri(c[0], c[1], c[2], c[3], c[4], c[5]); break;
    case TC_SHAPE_QUADFILL: { const int32_t q[8] = {c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7]}; p8_solid(); tc_poly(q, 4, 1); break; }
    default: break;
    }
}

static int point_fields(int kind) {
    return kind == TC_SHAPE_PSET || kind == TC_SHAPE_CIRC || kind == TC_SHAPE_CIRCFILL ? 2 : kind == TC_SHAPE_TRI || kind == TC_SHAPE_TRIFILL ? 6 : kind == TC_SHAPE_QUADFILL ? 8 : 4;
}

static void shape_halo(int kind, const int *c) {
    static const int8_t off[12][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}, {-2, 0}, {2, 0}, {0, -2}, {0, 2}};
    const int points = point_fields(kind);
    for (int i = 0; i < 12; i++) {
        int s[8];
        for (int j = 0; j < 8; j++) s[j] = j < points ? c[j] + off[i][j & 1] : c[j];
        shape_fill(kind, s);
    }
}

int tc_dlist_shapes(const tc_view *list, uint32_t n) {
    if (n > list->n / TC_SHAPE_FIELDS) n = list->n / TC_SHAPE_FIELDS;
    for (uint32_t k = 0; k < n; k++) {
        const int32_t kind = tcv_get(list, k * TC_SHAPE_FIELDS);
        if (kind < 0 || kind >= TC_SHAPE_KINDS) return -1;
    }
    const int pen = p8_pen();
    const unsigned fillp = p8_fillp_get();
    tc_algo_units(TC_ALGO_SHAPELIST_CALL + (uint64_t)n * TC_ALGO_SHAPELIST_RECORD);
    tc_chip_acc.pixels += TC_COST_DRAW_CALL;
    for (uint32_t k = 0; k < n; k++) {
        const uint32_t at = k * TC_SHAPE_FIELDS;
        const int kind = tcv_get(list, at), color = coord(list, at + 1), pattern = coord(list, at + 2), flags = coord(list, at + 3);
        int c[8];
        for (int j = 0; j < 8; j++) c[j] = coord(list, at + 4 + (uint32_t)j);
        if (flags & (TC_SHAPE_HALO | TC_SHAPE_PAPER)) {
            p8_set_pen(0);
            p8_fillp_set(0);
            if (flags & TC_SHAPE_HALO) shape_halo(kind, c);
            if (flags & TC_SHAPE_PAPER) shape_fill(kind, c);
        }
        p8_set_pen(color);
        p8_fillp_set(pattern ? (unsigned)pattern : fillp);
        shape_fill(kind, c);
        if ((flags & TC_SHAPE_OUTLINE) && SHAPE_FILLED[kind]) shape_outline(kind, c);
        p8_fillp_set(fillp);
    }
    p8_set_pen(pen);
    return (int)n;
}

int p8_c_drawlist(int kind, const uint8_t *list, int ll, int n, int stride, int color, int dash) {
    if (ll < 0 || ((uintptr_t)list & 3u)) return -1;
    tc_view v = {(uint8_t *)(uintptr_t)list, (uint32_t)ll / 4, TC_AK_F32};
    return tc_dlist_draw(kind, &v, n < 0 ? 0 : (uint32_t)n, stride <= 0 ? (uint32_t)tc_dlist_width(kind) : (uint32_t)stride, color, dash);
}
