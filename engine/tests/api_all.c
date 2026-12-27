/* Calls every function of the WASM API (tools/api.def). tests/api_all.lua must do exactly the same. */
#include "../include/tc_api.h"

enum { ALL = 0x7fffffff };

static int R[256], nr, rec2;
static void rec(int v) { if (nr < 256) R[nr++] = v; }

static const unsigned char SPRITE[8] = { 0x18, 0x3c, 0x7e, 0xff, 0xff, 0x7e, 0x3c, 0x18 };
static const unsigned char SFX[12] = { 2, 200, 184, 1, 0, 0, 0, 10, 60, 5, 20, 34 };
static char LONG[301];
static const int PTS[10] = { 340, 175, 360, 170, 370, 195, 350, 185, 335, 200 };
static const int PTS3[6] = { 20, 160, 70, 160, 45, 190 };
static int tm1, tm2;
static float TH[256], TC[40] = {8, 2, 20, 60, 0, 1, 0.1f, 0.995f, 200, 300, 160, 60000, 5, 1, 0.05f, 0.2f, 0.3f, 0.9f, 0, 1, 0, 0, -1, 3, 100, 200, 0.3f, 0.5f, 0, 2, 3, 0, 8, 4, 1};
static unsigned char TM[256], GH[32], GM[32];
static const unsigned short TP[12] = {0xFFFF, 0xAAAA, 0x5555, 0, 0xFF00, 0xF0F0, 0x0F0F, 0x00FF, 0xA5A5, 0x5A5A, 0xC3C3, 0x3C3C};
static float GCELL[72], GPORT[18] = {2, 0, 1, 5, 3, 2, 0, 18}, GC[36] = {2.5f, 3, 1, 1.5f, 0, -1, 0, 1, 200, 320, 185, 0, 0.1f, 0, 0, 0, 0, 1, 0, 1, 0.25f, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2};
static float GOUT[16], GARGS[7] = {2.5f, 3, 1.5f, 0, -1, 0, 100}, GCH[1] = {0}, GTR[5] = {0, 0, 2.5f, 3, 1.5f}, GPR[3] = {2.5f, 1.5f, 1};
static unsigned char GMAT[216], GTEX[16], GSEEN[36];
static float GC2[40], GPAN[8] = {3, 2, 0, 0.5f, 0.25f, 3, 2, 0}, GAP[7] = {1.5f, 2.5f, 1.5f, 1, 0, 0, 100};
static int q3(float x) { x *= 1000.0f; return (int)(x < 0 ? x - 0.5f : x + 0.5f); }
static const char TXT[] = "The quick brown fox jumps over the lazy dog", TXT2[] = "Привет, мир! Это текст в рамке.";

static int same(const char *a, const char *b, int n) { for (int i = 0; i < n; i++) if (a[i] != b[i]) return 0; return 1; }

static unsigned box_h = 3;
static void bh(float v) { union { float f; unsigned u; } b; b.f = v + 0.0f; box_h = (box_h * 31u + b.u) & 0x7fffffffu; }
static const float BX6[18] = {0, 0, 8, 8, 0, 1,  50, -2, 10, 20, 0, 1,  30, 10, 6, 6, 2, 2}, BX4[12] = {0, 0, 8, 8,  50, -2, 10, 20,  30, 10, 6, 6};
static const float BMOVE[5][2] = {{100, 30}, {100, 30}, {0, 0}, {100, 30}, {-20, -20}}, BQ[4][4] = {{45, 0, 10, 10}, {30, 10, 3, 3}, {0, 0, 0, 0}, {33, 12, 0, 0}};
static const int BMASK[5] = {-1, 2, -1, -1, -1}, BSTR[5] = {6, 6, 6, 4, 6};
static const unsigned char BGRID[12] = {0, 0, 0, 0, 1, 0, 2, 0, 4, 4, 4, 4};
static const float BG[5][6] = {{4, 4, 8, 8, 3, 40}, {4, 4, 8, 8, 40, 0}, {12, 14, 8, 8, -30, 5}, {4, 4, 8, 8, 100, 0}, {4.5f, 4, 8, 8, -0.4f, 0.4f}};
static const int BGM[5][4] = {{8, -1, 0, 0}, {8, 3, 0, 0}, {8, 1, 4, 0}, {8, 1, 0, 1}, {8, -1, 0, 0}};
static float BP[4][6] = {{15, 5, 25, 33, 12, 7}, {5, 25, 5, 8, 15, 7}, {5, 4, -3, 4, 9, -2}, {1, -3, 2, 3, -4, 5}};
static int box_hash(void) {
    float a[4], r[4], o[24];
    for (int k = 0; k < 5; k++) {
        for (int i = 0; i < 24; i++) o[i] = 0;
        a[0] = BMOVE[k][0]; a[1] = BMOVE[k][1];
        bh((float)boxes_move(BSTR[k] == 6 ? BX6 : BX4, (int)(BSTR[k] == 6 ? sizeof BX6 : sizeof BX4), 3, 0, a, 8, BMASK[k], BSTR[k], o, sizeof o, r, 12));
        bh(r[0]); bh(r[1]); bh(r[2]);
        for (int i = 0; i < 24; i++) bh(o[i]);
    }
    for (int i = 0; i < 24; i++) o[i] = 0;
    bh((float)boxes_move(BX6, sizeof BX6, 3, 0, BMOVE[0], 8, -1, 6, o, 8 * 4, r, 12)); bh(r[2]); bh(o[1]);
    bh((float)boxes_move(BX6, sizeof BX6, 3, 0, BMOVE[0], 8, -1, 6, o, 0, r, 12)); bh(r[0]); bh(r[2]);
    bh((float)boxes_move(BX6, sizeof BX6, 3, 0, BMOVE[0], 8, -1, 5, o, 0, r, 12));
    bh((float)boxes_move(BX6, sizeof BX6, 3, 7, BMOVE[0], 8, -1, 6, o, 0, r, 12));
    for (int k = 0; k < 4; k++) {
        for (int i = 0; i < 24; i++) o[i] = 0;
        bh((float)box_query(BX6, sizeof BX6, 3, BQ[k], 16, k == 1 ? 2 : -1, 6, o, sizeof o));
        for (int i = 0; i < 24; i++) bh(o[i]);
    }
    bh((float)box_query(BX4, sizeof BX4, 3, BQ[0], 16, -1, 4, o, 0));
    for (int k = 0; k < 5; k++) {
        a[0] = BG[k][0]; a[1] = BG[k][1]; a[2] = BG[k][2]; a[3] = BG[k][3];
        float g6[6] = {BG[k][0], BG[k][1], BG[k][2], BG[k][3], BG[k][4], BG[k][5]};
        bh((float)gridmove(BGRID, sizeof BGRID, 4, g6, sizeof g6, BGM[k][0], BGM[k][1], BGM[k][2], BGM[k][3], r, 16));
        bh(r[0]); bh(r[1]); bh(r[2]); bh(r[3]);
        bh((float)gridbox(BGRID, sizeof BGRID, 4, a, 16, 8, -1, k == 3, r, 12));
        bh(r[0]); bh(r[1]); bh(r[2]);
    }
    bh((float)gridmove(BGRID, sizeof BGRID, 0, BG[0], 24, 8, -1, 0, 0, r, 16));
    {
        float px[4], py[4], vx[4], vy[4], bf[2] = {0.5f, 0.75f};
        for (int i = 0; i < 4; i++) { px[i] = BP[0][i] + BP[1][i]; py[i] = BP[2][i]; vx[i] = BP[3][i]; vy[i] = BP[0][i + 1] * 0.25f; }
        bh((float)vec_collide(px, sizeof px, py, sizeof py, vx, sizeof vx, vy, sizeof vy, 4, BGRID, sizeof BGRID, 4, 4, -1, bf, 8));
        for (int i = 0; i < 4; i++) { bh(px[i]); bh(py[i]); bh(vx[i]); bh(vy[i]); }
        bh((float)vec_collide(px, sizeof px, py, sizeof py, vx, sizeof vx, vy, sizeof vy, 4, BGRID, sizeof BGRID, 0, 4, -1, bf, 8));
    }
    return (int)box_h;
}

static unsigned geom_h = 7;
static void gh(float v) { union { float f; unsigned u; } b; b.f = v + 0.0f; geom_h = (geom_h * 31u + b.u) & 0x7fffffffu; }
static const float GRECT[4][8] = {{0, 0, 10, 10, 8, 2, 10, 10}, {0, 0, 10, 10, 20, 0, 5, 5}, {4, 4, 2, 2, 0, 0, 10, 10}, {1.5f, 2.25f, 3.5f, 4, 3, 3, 2.5f, 2.5f}};
static const float GCIRC[4][6] = {{0, 0, 5, 8, 0, 5}, {0, 0, 3, 4, 3, 3}, {3, 3, 2, 3, 3, 4}, {10, 10, 1, 30, 30, 1}};
static const float GCRECT[4][7] = {{-3, -4, 6, 0, 0, 10, 10}, {2, 5, 1, 0, 0, 10, 10}, {-5, 5, 5, 0, 0, 10, 10}, {12.5f, 1.25f, 4, 0, 0, 10, 10}};
static const float GSEG[4][8] = {{0, 0, 10, 10, 0, 10, 10, 0}, {0, 0, 10, 0, 0, 5, 10, 5}, {0, 0, 10, 0, 5, 0, 5, 5}, {0, 0, 7, 3, 2, 8, 5, 1.5f}};
static const float GPOLY[10] = {0, 0, 10, 0, 10, 10, 5, 4, 0, 10}, GPPT[4][2] = {{5, 2}, {5, 8}, {20, 5}, {2.5f, 9}};
static int geom_hash(void) {
    float a[8], r[4];
    for (int k = 0; k < 4; k++) {
        for (int i = 0; i < 8; i++) a[i] = GRECT[k][i];
        gh((float)rect_hit(a, 32, r, 12)); gh(r[1]); gh(r[2]);
        for (int i = 0; i < 6; i++) a[i] = GCIRC[k][i];
        gh((float)circ_hit(a, 24, r, 12)); gh(r[1]); gh(r[2]);
        for (int i = 0; i < 7; i++) a[i] = GCRECT[k][i];
        gh((float)circ_rect(a, 28, r, 12)); gh(r[1]); gh(r[2]);
        for (int i = 0; i < 8; i++) a[i] = GSEG[k][i];
        gh((float)seg_hit(a, 32, r, 16)); gh(r[1]); gh(r[2]); gh(r[3]);
        a[0] = GPPT[k][0]; a[1] = GPPT[k][1];
        gh((float)in_poly(GPOLY, sizeof GPOLY, ALL, a, 8)); gh((float)in_poly(GPOLY, sizeof GPOLY, 3, a, 8));
    }
    return (int)geom_h;
}

static unsigned xf_h = 7;
static void xf(float v) { union { float f; unsigned u; } b; b.f = v + 0.0f; xf_h = (xf_h * 31u + b.u) & 0x7fffffffu; }
static const float XSRC[12] = {1, 2, 7, -3, 4.5f, 8, 0.25f, -6, 9, 12.5f, 0, 5}, XARGS[4] = {0.1f, 1.5f, 3, -2};
static const float X3SRC[12] = {1, 2, 3, -4, 5, 6, 0.5f, 0.25f, -1, 2, 4, 0.005f}, X3ARGS[12] = {0.5f, 1, 2, -1, 0.25f, 3, 2, 0, 1, 10, 20, 30}, XPARGS[4] = {100, 200, 120, 0.01f};
static int xform_hash(void) {
    float a[12], b[12], o[12];
    for (int i = 0; i < 12; i++) a[i] = b[i] = XSRC[i];
    xf((float)xform(a, sizeof a, 4, XARGS, sizeof XARGS, o, sizeof o, 3));
    xf((float)xform(b, sizeof b, 4, XARGS, sizeof XARGS, b, sizeof b, 3));
    for (int i = 0; i < 12; i++) { xf(o[i]); xf(b[i]); }
    xf((float)xform(a, sizeof a, 4, XARGS, sizeof XARGS, o, sizeof o, 1));
    xf((float)xform(a, sizeof a, 100, XARGS, sizeof XARGS, o, 20, 3));
    xf((float)xform3(X3SRC, sizeof X3SRC, 4, X3ARGS, sizeof X3ARGS, o, sizeof o));
    for (int i = 0; i < 12; i++) xf(o[i]);
    xf((float)project(X3SRC, sizeof X3SRC, 4, XPARGS, sizeof XPARGS, o, sizeof o));
    for (int i = 0; i < 12; i++) xf(o[i]);
    return (int)xf_h;
}
static unsigned dl_h = 11;
static void dh(int v) { dl_h = (dl_h * 31u + (unsigned)v) & 0x7fffffffu; }
static const float DL[32] = {5.5f, 8.25f, 60, 12, 100, 50.75f, 20.5f, 40, 33, 3, 90.9f, 20, 7, 55, 115, 5, 12, 12, 70, 30, 18, 50, 98, 14, 44, 44, 80, 8, 25, 25, 110, 55};
static int dlist_hash(void) {
    cls(0); color(7);
    dh(drawlist(DLIST_PSET, DL, sizeof DL, 100, 2, -1, 0));
    dh(drawlist(DLIST_LINE, DL, sizeof DL, 8, 4, 7, 3 + 2 * 256));
    dh(drawlist(DLIST_RECT, DL, sizeof DL, 3, 8, 7, 0));
    dh(drawlist(DLIST_CIRCFILL, DL, sizeof DL, 6, 4, 6, 0));
    dh(drawlist(DLIST_CIRC, DL, sizeof DL, 5, 2, 7, 0));
    dh(drawlist(9, DL, sizeof DL, 5, 2, 7, 0));
    dh(drawlist(DLIST_PSET, DL, sizeof DL, -1, 2, 7, 0));
    camera(-3, 2); clip(10, 10, 80, 40); pattern(3);
    dh(drawlist(DLIST_RECTFILL, DL, sizeof DL, 4, 4, 5, 0));
    dh(drawlist(DLIST_LINE, DL, sizeof DL, 8, 4, 7, 2 + 3 * 256));
    pattern(0); clip_reset(); camera(0, 0);
    for (int y = 0; y < 64; y += 2) for (int x = 0; x < 120; x += 2) dh(pget(x, y));
    return (int)dl_h;
}
static unsigned pic_h = 13;
static void ph(int v) { pic_h = (pic_h * 31u + (unsigned)v) & 0x7fffffffu; }
static int pic_hash(void) {
    static unsigned char p8[12 * 8], p4[5 * 6], p2[4 * 5], pal8[1024], pal4[64], pal2[16];
    for (int i = 0; i < 12 * 8; i++) p8[i] = (unsigned char)(i * 21 + i / 12 * 37);
    for (int i = 0; i < 5 * 6; i++) p4[i] = (unsigned char)(i * 29 + 7);
    for (int i = 0; i < 4 * 5; i++) p2[i] = (unsigned char)(i * 53 + 3);
    for (int i = 0; i < 256; i++) { pal8[4 * i] = (unsigned char)(i * 7); pal8[4 * i + 1] = (unsigned char)(i * 3); pal8[4 * i + 2] = (unsigned char)(i * 5); pal8[4 * i + 3] = 0; }
    for (int i = 0; i < 16; i++) { pal4[4 * i] = (unsigned char)(i * 17); pal4[4 * i + 1] = (unsigned char)(255 - i * 9); pal4[4 * i + 2] = (unsigned char)(i * 11); pal4[4 * i + 3] = 0; }
    for (int i = 0; i < 4; i++) { pal2[4 * i] = pal2[4 * i + 1] = pal2[4 * i + 2] = (unsigned char)(255 - i * 85); pal2[4 * i + 3] = 0; }
    cls(0); color(7);
    rectfill(0, 0, 60, 40);
    ph(blit_pal(p8, sizeof p8, 12, 8, 12, 4, 4, pal8, sizeof pal8, PAL_BPP8 | BLIT_OPAQUE));
    ph(blit_pal(p4, sizeof p4, 10, 6, 5, 20, 4, pal4, sizeof pal4, PAL_BPP4));
    ph(blit_pal(p2, sizeof p2, 16, 5, 4, 34, 4, pal2, sizeof pal2, PAL_BPP2 | BLIT_OPAQUE | PAL_BACKDROP | PAL_PREFER_BAYER));
    camera(-3, 2); clip(0, 20, 40, 12);
    ph(blit_pal(p8, sizeof p8, 12, 8, 12, 4, 20, pal8, sizeof pal8, PAL_BPP8 | BLIT_OPAQUE));
    clip_reset(); camera(0, 0);
    ph(blit_pal(p8, sizeof p8 - 1, 12, 8, 12, 4, 30, pal8, sizeof pal8, PAL_BPP8));
    ph(blit_pal(p8, sizeof p8, 12, 8, 12, 4, 30, pal8, sizeof pal8 - 4, PAL_BPP8));
    ph(blit_pal(p8, sizeof p8, 12, 8, 12, 4, 30, pal8, sizeof pal8, 3));
    ph(blit_pal(p8, sizeof p8, 0, 8, 12, 4, 30, pal8, sizeof pal8, PAL_BPP8));
    for (int y = 0; y < 40; y++) for (int x = 0; x < 60; x++) ph(pget(x, y));
    return (int)pic_h;
}
static unsigned sd_h = 7;
static unsigned sd_s = 12345;
static void sd(float v) { union { float f; unsigned u; } b; b.f = v != v ? -77.0f : v + 0.0f; sd_h = (sd_h * 31u + b.u) & 0x7fffffffu; }
static int sd_next(void) { sd_s = (sd_s * 1103515245u + 12345u) & 0x7fffffffu; return (int)((sd_s >> 8) % 100u); }
static void sd_neg(int *a, int n) { for (int i = 0; i < n; i++) a[i] = -1; }
static int sort_hash(void) {
    static const int IDX[10] = {3, 0, 23, 24, -1, 7, 7, 2, 100, 9}, SIDX[7] = {2, 5, 2, 11, 12, -1, 0}, S2[3] = {4, 0, 3};
    static const float LH_SEL[2] = {-1, 2}, LH_U[2] = {2, 5}, LH_MASK[2] = {3, 9};
    unsigned char u[24], gu[6], su[9];
    short r[24], go[10], go2[10], sc2[9], pl[12];
    int w[24], sc[12], o24[24], o10[10], pold[6];
    float f[18];
    union { float f; unsigned u; } nanbits;
    nanbits.u = 0x7fc00000u;
    sd_s = 12345; sd_h = 7;
    for (int i = 0; i < 24; i++) { u[i] = (unsigned char)sd_next(); r[i] = (short)(sd_next() - 50); w[i] = sd_next() * 1000 - 40000; }
    sd((float)array_sort(u, 24, 0, 0, 0, 1, ALL)); for (int i = 0; i < 24; i++) sd(u[i]);
    sd((float)array_sort(r, 48, 3, 1, 1, 3, ALL)); for (int i = 0; i < 24; i++) sd(r[i]);
    sd((float)array_sort(w, 96, 4, 2, 0, 4, 5)); for (int i = 0; i < 24; i++) sd(w[i]);
    for (int i = 0; i < 9; i++) { f[2 * i] = (float)(sd_next() % 7 - 3); f[2 * i + 1] = (float)i; }
    f[4] = nanbits.f; f[10] = nanbits.f;
    sd((float)array_sort(f, 72, 5, 0, 1, 2, ALL)); for (int i = 0; i < 18; i++) sd(f[i]);
    for (int i = 0; i < 10; i++) { go[i] = 5; go2[i] = 5; }
    sd((float)array_gather(go, 20, 3, r, 48, 3, IDX, 40, 4, 1, -1)); for (int i = 0; i < 10; i++) sd(go[i]);
    sd((float)array_gather(go2, 20, 3, r, 48, 3, IDX, 40, 4, 2, 15)); for (int i = 0; i < 10; i++) sd(go2[i]);
    for (int i = 0; i < 6; i++) gu[i] = 9;
    sd((float)array_gather(gu, 6, 0, f, 72, 5, IDX, 40, 4, 1, -1)); for (int i = 0; i < 6; i++) sd(gu[i]);
    for (int i = 0; i < 12; i++) sc[i] = 0;
    sd((float)array_scatter(sc, 48, 4, SIDX, 28, 4, w, 96, 4, 1, -1)); for (int i = 0; i < 12; i++) sd(sc[i]);
    for (int i = 0; i < 9; i++) sc2[i] = 3;
    sd((float)array_scatter(sc2, 18, 3, S2, 12, 4, r, 48, 3, 2, -1)); for (int i = 0; i < 9; i++) sd(sc2[i]);
    sd_neg(o24, 24);
    sd((float)array_select(u, 24, 0, o24, 96, LH_U, 8, -1, 0, ALL)); for (int i = 0; i < 24; i++) sd(o24[i]);
    sd_neg(o10, 10);
    sd((float)array_select(u, 24, 0, o10, 40, LH_MASK, 8, 15, 4, 20)); for (int i = 0; i < 10; i++) sd(o10[i]);
    sd_neg(o24, 24);
    sd((float)array_select(f, 72, 5, o24, 96, LH_SEL, 8, -1, 0, ALL)); for (int i = 0; i < 24; i++) sd(o24[i]);
    sd_neg(o24, 24);
    sd((float)array_select(f, 72, 5, o24, 96, LH_SEL, 8, 3, 1, 12)); for (int i = 0; i < 24; i++) sd(o24[i]);
    for (int i = 0; i < 12; i++) pl[i] = (short)(sd_next() % 3);
    sd_neg(pold, 6);
    sd((float)cull(pl, 24, 3, 6, 2, 0, pold, 24, LH_U, 0)); for (int i = 0; i < 12; i++) sd(pl[i]); for (int i = 0; i < 6; i++) sd(pold[i]);
    for (int i = 0; i < 9; i++) su[i] = (unsigned char)(sd_next() % 6);
    sd_neg(pold, 6);
    sd((float)cull(su, 9, 0, ALL, 3, 1, pold, 12, LH_U, 8)); for (int i = 0; i < 9; i++) sd(su[i]); for (int i = 0; i < 6; i++) sd(pold[i]);
    sd((float)cull(su, 9, 0, -1, 3, 1, pold, 0, LH_U, 8)); for (int i = 0; i < 9; i++) sd(su[i]);
    sd((float)cull(f, 72, 5, ALL, 2, 1, pold, 0, LH_U, 8)); for (int i = 0; i < 18; i++) sd(f[i]);
    return (int)sd_h;
}

TC_EXPORT("init") void init(void) {
    for (int i = 0; i < 256; i++) { TH[i] = (float)(((i % 16) * 5 + (i / 16) * 3) % 17) * 2.0f; TM[i] = (unsigned char)(1 + i % 3); }
    for (int z = 0; z < 6; z++) for (int x = 0; x < 6; x++) { int in = x >= 1 && x <= 4 && z >= 1 && z <= 4; GCELL[(z * 6 + x) * 2] = in && x == 2 && z == 2 ? 0.5f : 0; GCELL[(z * 6 + x) * 2 + 1] = in ? 3.0f : 0.0f; }
    for (int i = 0; i < 216; i++) GMAT[i] = (unsigned char)(1 + i % 3);
    for (int i = 0; i < 16; i++) GTEX[i] = (unsigned char)(i * 37 + 11);
    for (int i = 0; i < 36; i++) GC2[i] = GC[i];
    GC2[23] = 32; GC2[36] = 2; GC2[37] = 8; GC2[38] = 8;
    for (int i = 0; i < 32; i++) { GH[i] = (unsigned char)((i * 7) % 50); GM[i] = (unsigned char)(1 + i % 3); }
}

TC_EXPORT("update") void update(void) {
    char buf[8];
    int f = frame();
    if (f == 0) {
        rec(btn(BTN_A)); rec(btnp(BTN_A, -1, 0)); rec(btnr(BTN_A)); rec(btn(BTN_LEFT)); rec(btnp(BTN_RIGHT, -1, 0));
        rec(btnp(BTN_A, 1, 2)); rec(btnp(BTN_LEFT, 1, 2)); rec(btnp(BTN_RIGHT, 1, 2));
        srand(7); rec(rndi(1000)); rec(rndi(1000)); rec(rndi(1)); rec(rndi(0)); rec(has("sound") + 2 * has("music") + 4 * has("save") + 8 * has("algo") + 16 * has("mouse"));
        rec(set_fps(61)); rec(set_fps(60)); rec(frame());
        sfx(SFX); tone(440, 100, WAVE_SQ50, 200);
        rec(tone_at(2, 660, 60, WAVE_SQ25, 150)); rec(sfx_at(3, SFX)); rec(tone_at(0, 330, 50, WAVE_TRI, 120));
        for (int i = 0; i < 40; i++) rec2 = tone_at(5, 220, 30, WAVE_SAW, 100);
        rec(rec2); snd_clear(); rec(tone_at(1, 880, 40, WAVE_SQ12, 160)); rec(sfx_at(2, SFX));
        rec(save_put(100, "hello", 5));
        rec(save_get(100, buf, 5) == 0 && same(buf, "hello", 5));
        rec(save_get(5000, buf, 4) < 0 ? -1 : 0);
        rec(save_put(4094, "abcd", 4)); rec(save_put(5000, "x", 1));
        { char lc[16]; rec(lang(lc, 16)); rec(lang(lc, 4)); }
        { static const unsigned char pcm[7] = {0xe8, 0x03, 0x30, 0xf8, 0xb8, 0x0b, 'x'}; rec(PCM_RING); rec(PCM_RATE); rec(pcm_free()); rec(pcm_push(pcm, 7)); rec(pcm_free()); rec(pcm_push(pcm, 0)); rec(pcm_square(440, 10, 64, 50)); rec(pcm_free()); rec(pcm_square(0, 5, 64, 50)); rec(pcm_square(1000, 0, 64, 50)); rec(pcm_free()); }
        rec(set_scale(2)); rec(width()); rec(height());
        rec(set_scale(1)); rec(width()); rec(height());
        rec(set_scale(9));
        rec(invert(0)); rec(invert(5)); rec(invert(1)); rec(invert(1));
        hints_begin(); rec(hint("a", "jump high")); rec(hint("q", "x")); rec(hint("lr", "move")); hints_show(HINTS_PIN);
        clip(0, 0, 1, 1); rec(text_scaled("W", 0, 0, 0, 0)); rec(text_scaled("W", 0, 0, 99, 99)); clip_reset();
        rec(music_begin(120, 0)); rec(music_inst(0, SFX)); rec(music_mml(0, "o4 l8 cde", 9)); rec(music_note(1, 100, 440, 200, 255, -1)); rec(music_go()); rec(music_pause(1)); rec(music_playing() ? 1 : 0); rec(music_pause(0));
        rec(music_module("not a module", 12, 0));
        music_reg(1, 50, 330, 200, -1); music_vol(-1, 200); music_mute(1, 1); music_tempo(100); rec(music_pos() >= 0 ? 1 : 0); rec(music_playing() ? 1 : 0);
        voice_stop(7); wave_table(0, "0123456789abcdef"); music_stop(0); rec(music_pause(1));
        tm1 = timer_start(2, 0); tm2 = timer_start(1, 1); rec(tm1); rec(tm2); rec(timer_start(9, 0) > tm2);
        timer_cancel(timer_start(7, 0)); timer_cancel(tm1 + 1000); rec(timer_next());
    } else if (f == 1) {
        rec(timer_next() == tm2); rec(timer_next());
        timer_clear(); rec(timer_next());
        rec(btn(BTN_A)); rec(btnr(BTN_A)); rec(btn(BTN_LEFT)); rec(btnp(BTN_LEFT, -1, 0));
        rec(btnp(BTN_A, 1, 2)); rec(btnp(BTN_LEFT, 1, 2));
        rec(box_hash());
        rec(geom_hash());
        rec(xform_hash());
        rec(sort_hash());
        rec(dlist_hash());
        rec(pic_hash());
    }
}

TC_EXPORT("draw") void draw(void) {
    if (!LONG[0]) for (int i = 0; i < 300; i++) LONG[i] = 'x';
    cls(0); color(7); pattern(0);
    psetc(5, 5, 7); psetc(6, 5, 7); psetc(6, 5, 0); pset(8, 5, 7);
    line(10, 10, 100, 40); hline(10, 90, 50);
    rect(10, 60, 49, 79); rectfill(60, 60, 99, 79); rect_wh(110, 60, 40, 20); rectfill_wh(160, 60, 40, 20);
    circ(150, 40, 20); circfill(150, 100, 15);
    pattern(2); rectfill(200, 20, 249, 49);
    pattern(7); fillp_opaque(1); rectfill(260, 20, 309, 49); fillp_opaque(0); pattern(0);
    camera(5, 5); rect(0, 150, 29, 179); camera(0, 0);
    clip(300, 100, 40, 40); rectfill(280, 90, 379, 189); clip_reset();
    blit(SPRITE, 8, 8, 20, 100, 0);
    blit(SPRITE, 8, 8, 40, 100, BLIT_FLIP_X | BLIT_FLIP_Y);
    blit(SPRITE, 4, 8, 60, 100, BLIT_ROT_90 | BLIT_OPAQUE);
    int w1 = print("Hello Привет", 10, 200);
    int w2 = text_scaled(LONG, 0, 220, 1, 1);
    int w3 = text_scaled("Hi", 300, 10, 3, 3);
    int w4 = text_scaled("A\nBC", 350, 150, 2, 2);
    int f1 = font(1), w5 = print("Привет ⒶⒷ", 10, 170), f2 = font(2), w6 = print("Привет ⒶⒷ", 150, 170), f3 = font(9), w7 = text_width("Hello");
    font(0);
    tri(330, 60, 360, 60, 345, 90); trifill(365, 60, 395, 60, 380, 90); poly(PTS, sizeof PTS, 1); poly(PTS3, sizeof PTS3, 0); polyfill(PTS, sizeof PTS);
    rspr(SPRITE, 8, 8, 345, 120, 8192, 512, 384, 0); rspr(SPRITE, 8, 8, 380, 120, -4096, 256, 256, BLIT_OPAQUE);
    int dm1 = drawmode(DRAW_XOR); rectfill(340, 100, 390, 115); int dm2 = drawmode(DRAW_PAPER); line(335, 108, 395, 108); int dm3 = drawmode(DRAW_INK); int dm4 = drawmode(9);
    int dz1 = dither(8); rectfill(20, 130, 60, 150); int dz2 = dither(16); dither(4); blit(SPRITE, 8, 8, 70, 135, 0); circfill(100, 140, 8); dither(16);
    int tb1 = textbox(TXT, sizeof TXT - 1, 5, 25, 140, ALIGN_CENTER), tb2 = textbox_size(TXT, sizeof TXT - 1, 140);
    int tb3 = textbox(TXT2, sizeof TXT2 - 1, 150, 190, 100, ALIGN_RIGHT), ts1 = textstep(5), tw1 = text_width("abc"); print("stepped", 150, 130); int ts2 = textstep(0);
    int to1 = text_outline("Outline", 300, 190, 1, 1), bi1 = button_icon(BTN_A, 300, 205), bi2 = button_icon(ICON_DPAD, bi1 + 2, 205);
    int so1 = sprite_outline(1); blit(SPRITE, 8, 8, 200, 130, 0); int so2 = sprite_outline(0); blit(SPRITE, 8, 8, 220, 130, 0);
    clip(250, 140, 140, 90); int tr1 = terrain(TH, sizeof TH, TM, sizeof TM, 16, TP, sizeof TP, TC, sizeof TC, TM, 0, 0); int tr2 = terrain(TH, sizeof TH, TM, sizeof TM, 16, TP, sizeof TP, TC, sizeof TC, TM, 0, 0);
    int pl1 = planet(GH, sizeof GH, GM, sizeof GM, TP, sizeof TP, TC, sizeof TC); clip_reset();
    clip(250, 140, 140, 90);
    int gv1 = gridview(GCELL, sizeof GCELL, GMAT, sizeof GMAT, 6, TP, sizeof TP, GPORT, sizeof GPORT, GC, sizeof GC, TP, 0, TP, 0, TP, 0);
    clip_reset();
    clip(120, 160, 110, 70);
    int gv2 = gridview(GCELL, sizeof GCELL, GMAT, sizeof GMAT, 6, TP, sizeof TP, GPORT, sizeof GPORT, GC2, sizeof GC2, GTEX, sizeof GTEX, GPAN, sizeof GPAN, GSEEN, sizeof GSEEN);
    clip_reset();
    unsigned gk = 0, gn = 0;
    for (int i = 0; i < 36; i++) gn += (unsigned)GSEEN[i] * (unsigned)(i + 1);
    for (int y = 160; y < 230; y += 3) for (int x = 120; x < 230; x += 3) gk = gk * 31u + (unsigned)pget(x, y);
    int gr1 = grid_ray(GCELL, sizeof GCELL, GMAT, sizeof GMAT, 6, GPORT, sizeof GPORT, TP, 0, GARGS, sizeof GARGS, GOUT, sizeof GOUT), gr2 = q3(GOUT[1]), gr3 = q3(GOUT[10]), gr4 = q3(GOUT[11]);
    int gq1 = grid_ray(GCELL, sizeof GCELL, GMAT, sizeof GMAT, 6, GPORT, sizeof GPORT, GPAN, sizeof GPAN, GAP, sizeof GAP, GOUT, sizeof GOUT), gq2 = (int)GOUT[0], gq3 = q3(GOUT[1]), gq4 = (int)GOUT[2], gq5 = q3(GOUT[9]);
    int gt1 = portal_transform(GCELL, sizeof GCELL, GMAT, sizeof GMAT, 6, GPORT, sizeof GPORT, GCH, sizeof GCH, GTR, sizeof GTR, GOUT, sizeof GOUT), gt2 = q3(GOUT[0]), gt3 = q3(GOUT[1]), gt4 = q3(GOUT[2]), gt5 = q3(GOUT[3]);
    int gp1 = grid_project(GCELL, sizeof GCELL, GMAT, sizeof GMAT, 6, GPORT, sizeof GPORT, GC, sizeof GC, GCH, sizeof GCH, GPR, sizeof GPR, GOUT, sizeof GOUT), gp2 = q3(GOUT[0]), gp3 = q3(GOUT[1]), gp4 = q3(GOUT[2]);
    if (frame() == 1) {
        rec(so1); rec(so2); rec(tr1); rec(tr2); rec(pl1); rec(terrain_top(300)); rec(terrain_top(100)); rec(terrain_dist(300)); rec(terrain_dist(100));
        rec(dm1); rec(dm2); rec(dm3); rec(dm4); rec(dz1); rec(dz2); rec(tb1); rec(tb2); rec(tb3); rec(ts1); rec(tw1); rec(ts2); rec(to1); rec(bi1); rec(bi2);
        rec(pget(5, 5)); rec(pget(6, 5)); rec(pget(10, 10)); rec(pget(80, 50)); rec(pget(0, 0));
        rec(pget(150, 20)); rec(pget(150, 100)); rec(pget(310, 110)); rec(pget(290, 110)); rec(pget(23, 100));
        rec(w1); rec(w2); rec(text_width("Hello")); rec(text_width(LONG)); rec(text_width("")); rec(w3); rec(w4);
        rec(f1); rec(w5); rec(f2); rec(w6); rec(f3); rec(w7); rec(font(0)); rec(text_width("Hello"));
        rec(pget(310, 18)); rec(rndi(1000)); rec(rndi(1000));
        rec(gv1); rec(gv2); rec((int)(gk & 0x7fffffff)); rec((int)gn); rec(gr1); rec(gr2); rec(gr3); rec(gr4); rec(gq1); rec(gq2); rec(gq3); rec(gq4); rec(gq5); rec(gt1); rec(gt2); rec(gt3); rec(gt4); rec(gt5); rec(gp1); rec(gp2); rec(gp3); rec(gp4);
        for (int i = 0; i < 12; i++) rec(pget(260 + i * 10, 150 + i * 6));
    } else if (frame() == 2) {
        char kb[8];
        R[253] = kbd_open("Name?", "ab", 5, KBD_UPPER); R[254] = kbd_open("again", "", 16, 0); R[255] = kbd(kb, sizeof kb);
        save_put(0, R, (int)sizeof R);
    }
}
