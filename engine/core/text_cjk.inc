/* The CJK glyphs in font_data_cjk.h are from Fusion Pixel Font (tools/mkfont_cjk.py). */
#include "font_data_cjk.h"

static int wide_cp(uint32_t cp) {
    return (cp >= 0x3000 && cp <= 0x30FF) || (cp >= 0x3400 && cp <= 0x4DBF) || (cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0xF900 && cp <= 0xFAFF)
        || (cp >= 0xFF01 && cp <= 0xFF60) || (cp >= 0xFFE0 && cp <= 0xFFE6);
}

int tc_cells(uint32_t cp) { return tc.icons && tc_icon_cell(cp, 0, 0, 0) ? 2 : tc.font != TC_FONT_SHEET && wide_cp(cp) ? 2 : 1; }

static int in_list(uint32_t cp, const uint32_t *list) {
    for (; *list; list++) if (*list == cp) return 1;
    return 0;
}

static const uint32_t NO_START[] = { 0x3001, 0x3002, 0xFF0C, 0xFF0E, 0xFF1A, 0xFF1B, 0xFF01, 0xFF1F, 0xFF09, 0xFF3D, 0xFF5D, 0x3009, 0x300B, 0x300D, 0x300F, 0x3011, 0x3015,
    0x30FC, 0x30FB, 0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x3063, 0x3083, 0x3085, 0x3087, 0x308E, 0x30A1, 0x30A3, 0x30A5, 0x30A7, 0x30A9, 0x30C3, 0x30E3, 0x30E5, 0x30E7,
    0x30EE, ',', '.', ';', ':', '!', '?', ')', ']', '}', 0x2026, 0x201D, 0x2019, 0 };
static const uint32_t NO_END[] = { 0xFF08, 0xFF3B, 0xFF5B, 0x3008, 0x300A, 0x300C, 0x300E, 0x3010, 0x3014, '(', '[', '{', 0x201C, 0x2018, 0 };

int tc_break_ok(uint32_t before, uint32_t after) {
    return (wide_cp(before) || wide_cp(after)) && !in_list(after, NO_START) && !in_list(before, NO_END);
}

/* Bit 15 of each row is the leftmost pixel. */
static void cjk_cell(const font_t *f, uint32_t cp, uint16_t *rows) {
    const int big = f == &FONTS[2], gh = f == &FONTS[0] ? 10 : 12, shift = f == &FONTS[0] ? 1 : big ? 2 : 0;
    const int count = gh == 10 ? TC_CJK10_COUNT : TC_CJK12_COUNT;
    const uint16_t *cps = gh == 10 ? tc_cjk10_cp : tc_cjk12_cp;
    for (int r = 0; r < f->h; r++) rows[r] = 0;
    int lo = 0, hi = count - 1, at = -1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (cps[mid] == cp) { at = mid; break; }
        if (cps[mid] < cp) lo = mid + 1; else hi = mid - 1;
    }
    if (at < 0) return;
    const uint16_t *g = gh == 10 ? tc_cjk10_rows[at] : tc_cjk12_rows[at];
    for (int r = 0; r < gh; r++) rows[r + (big ? 2 : 0)] = (uint16_t)(g[r] >> shift);
}
