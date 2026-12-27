static inline int pmod(int a, int n) { int m = a % n; return m < 0 ? m + n : m; }

/* In a bitmap column, the top row is the most significant bit of the first byte. */
typedef struct { const uint8_t *col; uint16_t pat; int tx, texh; } wall_src;
static inline int src_ink(const wall_src *s, int ty) {
    if (!s->col) return !paper(s->pat, s->tx, ty);
    int r = s->texh - 1 - pmod(ty, s->texh);
    return s->col[r >> 3] >> (7 - (r & 7)) & 1;
}

void gv_wall(const gv *v, gv_rows r, const tc_vcam *cam, gv_wall_at w) {
    int r0 = r.r0, r1 = r.r1;
    if (r1 <= r0) return;
    wall_src src;
    float inv = v->dtex_inv;
    const int bitmap = v->ext.tex && w.mat >= v->ext.texmat;
    if (bitmap) {
        int tile = w.mat - v->ext.texmat, tx = pmod(ifl(w.u * v->ext.tex_inv), v->ext.texw);
        if (tile >= v->ext.ntex) tile = v->ext.ntex - 1;
        if (w.face == GRID_N || w.face == GRID_W) tx = v->ext.texw - 1 - tx;                       /* Mirror the faces where u increases to the viewer's left, so that a picture looks the same from every side. */
        src = (wall_src){v->ext.tex + ((size_t)tile * (size_t)v->ext.texw + (size_t)tx) * (size_t)v->ext.texcb, 0, 0, v->ext.texh};
        inv = v->ext.tex_inv;
        v->part->units += TC_COST_GRID_TEX_COLUMN;
    } else src = (wall_src){NULL, pattern(v, w.mat, w.face), ifl(w.u * v->dtex_inv), 0};
    v->part->painted += (uint32_t)(r1 - r0);
    if (v->edges) gv_piece(v, r0, r1, gv_id_wall(cam->key, w.face, w.plane));
    float k = cam->hs * w.t / v->f, c0 = (cam->h + k * v->hor) * inv, c1 = k * inv;
    v->part->units += (uint32_t)(r1 - r0) * (uint32_t)v->cw * TC_COST_GRID_WALL_PIXEL;
    int from = r0, cur = -1;
    for (int y = r0; y < r1;) {
        int ty = ifl(c0 - c1 * ((float)y + 0.5f)), ye = y + 1;
        if (c1 != 0.0f) {
            float edge = (c0 - (float)(c1 > 0.0f ? ty : ty + 1)) / c1 - 0.5f;
            ye = ifl(edge) + 1;
            ye = ye <= y ? y + 1 : ye > r1 ? r1 : ye;
            while (ye > y + 1 && ifl(c0 - c1 * ((float)(ye - 1) + 0.5f)) != ty) ye--;
            while (ye < r1 && ifl(c0 - c1 * ((float)ye + 0.5f)) == ty) ye++;
        } else ye = r1;
        int ink = src_ink(&src, ty);
        v->part->units += TC_COST_GRID_RUN;
        if (ink != cur) { if (cur >= 0) vrun(v, r.x, from, y, cur); from = y; cur = ink; }
        y = ye;
    }
    vrun(v, r.x, from, r1, cur);
}

static void flat_rows(const gv *v, gv_rows r, uint16_t pat) {
    if (v->stripes && tc.plain) {
        uint8_t rows[4] = {0, 0, 0, 0}, mask = 0;
        for (int i = 0; i < v->cw && r.x + i < v->x1; i++) {
            const uint8_t m = (uint8_t)(0x80 >> ((r.x + i) & 7));
            mask |= m;
            for (int j = 0; j < 4; j++) if (!paper(pat, r.x + i, j)) rows[j] |= m;
        }
        tc_col_block_raw(r.x, r.r0, r.r1, mask, rows);
        return;
    }
    for (int y = r.r0; y < r.r1; y++)
        for (int i = 0; i < v->cw && r.x + i < v->x1; i++) tc_col_put(r.x + i, y, !paper(pat, r.x + i, y));
}

_Static_assert(sizeof(tc_ptab) == TC_PANELS_BYTES, "arena.h sizes the panel tables' lease by TC_PANELS_BYTES");
#ifdef TC_ARENA_HOST      /* On a chip without PSRAM, the first gridview with panels leases the table (arena.h). */
#define panel_table (*(tc_ptab *)tc_arena_leased(TC_LEASE_PANELS))
#else
static tc_ptab panel_table TC_BIG_BSS;
#endif

int gv_panels_load(tc_grid *g, const char **why) {
    g->ptab = NULL;
    if (g->panels.len && !tc_ondemand(TC_LEASE_PANELS)) { *why = "gridview: not enough memory for the panel table (the program holds the rest of its memory)"; return -1; }
    if (tc_grid_panels(g, &panel_table, why)) return -1;
    if (g->ptab) tc_chip_acc.pixels += (uint32_t)(g->panels.len / (GRID_PANEL_FIELDS * 4)) * TC_COST_GRID_PANEL_TABLE;
    return 0;
}

int gv_panel_hit(const gv *v, const tc_vcam *cam, int panel, float dcx, float dcz, float t, float tb, gv_wall_at *w) {
    const tc_grid *g = v->g;
    float tp, across;
    const int face = tc_grid_panel_hit(g, panel, cam->px, cam->pz, dcx, dcz, t, tb, &tp, &across);
    if (face < 0) return 0;
    const int up = face == GRID_W || face == GRID_S, mat = (int)floorf(ldf(&g->panels, (size_t)panel * GRID_PANEL_FIELDS + (size_t)(up ? 5 : 6)) + 0.5f);
    *w = (gv_wall_at){tp, across * v->K, mat < 0 ? 0 : mat > 255 ? 255 : mat, face, 100000 + (int)((size_t)g->ptab->cell[panel] & 0xFFFFF)};
    return 1;
}
