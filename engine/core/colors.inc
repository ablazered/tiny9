/* Entry 0 is the board's own color pair, entry k >= 1 is t9_color_presets[k - 1] (boards/colors.json). Panels without color have no Colors row. */
#include "../../boards/generated/t9_colors.h"

static TC_STATE int color_sel, color_loaded;

static void color_load(void) {
    if (color_loaded) return;
    color_loaded = 1;
    const int v = tc_host_setting_load("colors", T9_COLOR_PRESETS);
    if (v >= 0 && v <= T9_COLOR_PRESETS) color_sel = v;
}

int tc_colors_available(void) { return tc_board_now()->color != 0; }
int tc_color_count(void) { return T9_COLOR_PRESETS + 1; }
int tc_colors(void) { color_load(); return color_sel; }

void tc_set_colors(int idx) {
    color_loaded = 1;
    color_sel = idx < 0 || idx > T9_COLOR_PRESETS ? 0 : idx;
    tc_host_setting_store("colors", color_sel);
}

const char *tc_color_name(int idx, int language) {
    static const char *const board[9] = T9_COLOR_BOARD_NAMES;
    if (language < 0 || language >= TC_LANGS) language = TC_LANG_EN;
    if (idx <= 0 || idx > T9_COLOR_PRESETS) return board[language];
    return t9_color_presets[idx - 1].name[language];
}

void tc_color_entry(int idx, uint32_t *ink, uint32_t *paper) {
    const tc_board *b = tc_board_now();
    const int own = idx <= 0 || idx > T9_COLOR_PRESETS;
    *ink = own ? b->ink : t9_color_presets[idx - 1].ink;
    *paper = own ? b->paper : t9_color_presets[idx - 1].paper;
}

uint32_t tc_color_ink(void) { uint32_t i, p; tc_color_entry(tc_colors_available() ? tc_colors() : 0, &i, &p); return i; }
uint32_t tc_color_paper(void) { uint32_t i, p; tc_color_entry(tc_colors_available() ? tc_colors() : 0, &i, &p); return p; }
