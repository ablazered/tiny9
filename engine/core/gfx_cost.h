/* Costs of the graphics calls in the chip cost model, on top of the written pixels. Unit: 4 ns. _64THS values are in 1/64 of a unit. */
#ifndef TC_GFX_COST_H
#define TC_GFX_COST_H

enum {
    TC_PRESENT_COPY_DIV = 68,
    TC_COST_SPAN_ROW = 100,
    TC_COST_HSPAN = 365,
    TC_FILL_PX_PER_UNIT = 16,
    TC_COST_CLS_BYTE_64THS = 96,
    TC_COST_STRETCH_ROW = 110,
    TC_COST_STRETCH_PIXEL = 36,
    TC_COST_STRETCH_SPAN = 108,
    TC_COST_STRETCH_SPAN_PX = 5,
    TC_COST_EXPAND_CALL = 188,
    TC_COST_EXPAND_ROW = 113,
    TC_COST_EXPAND_BYTE = 113,
    TC_COST_EXPAND_DEST_ROW = 94,
    TC_COST_EXPAND_DEST_BYTE = 83,
    TC_COST_MAP_CELL = 28,
    TC_COST_MAP_TILE = 525,
    TC_COST_DOT = 120,
    TC_COST_PSET = 66,
    TC_COST_VSPAN_PIXEL = 68,
    TC_COST_LINE_STEP = 35,
    TC_COST_OVAL_ROW = 3050,
    /* spr, map and blit without rotation: cost per row and per screen byte */
    TC_COST_BLIT_ROW = 39,
    TC_COST_BLIT_BYTE = 80,
    TC_COST_BLIT_MODE_ROW = 16,
    TC_COST_BLIT_DITHER_ROW = 34,
    TC_COST_BLIT_MODE_BYTE = 48,
    TC_COST_BLIT_FLIP_BYTE = 88,  /* Extra per byte for a blit mirrored left to right, in any mode. Replaces TC_COST_BLIT_MODE_BYTE. */
    TC_COST_BLIT_ROT_QUARTERS = 294,      /* with a rotation: units per 4 pixels of the clipped box */
    TC_COST_BLIT_ROT_MODE_QUARTERS = 82,
    TC_COST_PAL_TONES_QUARTERS = 70,     /* blit_pal: units per 4 pixels of the clipped box, on top of the blit */
    TC_COST_PAL_THRESHOLD_QUARTERS = 50,
    TC_COST_PAL_BAYER_QUARTERS = 66,
    TC_COST_PAL_ATKINSON_QUARTERS = 210,
    TC_COST_GLYPH_CELL_64THS = 820,
    TC_COST_MODE_PIXEL = 145,     /* the _MODE_ prices apply while dither, drawmode or a target sheet is on (tc.plain is 0) */
    TC_COST_MODE_ROW = 100,
    TC_COST_PUT_BITS = 200,
    TC_COST_POLY_CALL = 300,
    TC_COST_POLY_LINES_CALL = 60,
    TC_COST_POLY_EDGE_ROW = 36,
    TC_COST_POLY_ROW = 300,
    TC_COST_POLY_SEGMENT = 670,
    TC_COST_RSPR_CALL = 50,
    TC_COST_RSPR_PIXEL = 80,
    TC_COST_TEXTBOX_CALL = 4,
    TC_COST_TEXTBOX_CHARS = 1,
    TC_COST_GRAB_CALL = 830,
    TC_COST_GRAB_PIXEL_TENTHS = 24,
    TC_COST_PACK_CALL = 1500,
    TC_COST_PACK_ROW = 190,
    TC_COST_PACK_BYTE = 28,
    TC_COST_PACK_SHIFT_BYTE = 73,
    TC_COST_SHEETCOLS_PIXEL = 72,
    TC_COST_MAPMOVE_CALL = 20,
    TC_COST_MAPMOVE_CELL = 208,
    TC_COST_SPRLIST_CALL = 10,
    TC_COST_SPRLIST_ITEM = 1336,
    TC_COST_COL_ROW = 13,
    TC_COST_TERRAIN_CALL = 1000,
    TC_COST_TERRAIN_COLUMN = 2350,
    TC_COST_COL_ROW_COLUMN = 8,
    TC_COST_COL_RUN_ROWS = 8,
    TC_COST_TERRAIN_SAMPLE = 580,
    TC_COST_TERRAIN_AUTO_PERMILLE = 1110,
    TC_COST_TERRAIN_FIXED_PERMILLE = 40,
    TC_COST_PLANET_RAY = 840,
    TC_COST_PLANET_ROW = 4,
    TC_COST_PLANET_REFINE = 690,
    TC_COST_PLANET_CALL = 1000,
    TC_COST_PLANET_HIT = 1000,
    TC_COST_GRID_CALL = 16,
    TC_COST_GRID_COLUMN = 60,
    TC_COST_GRID_STEP = 1280,
    TC_COST_GRID_PORTAL = 300,
    TC_COST_GRID_WALL_PIXEL = 9,
    TC_COST_GRID_RUN = 220,
    TC_COST_GRID_FLAT_PIXEL = 21,
    TC_COST_GRID_PLANE_PIXEL = 200,
    TC_COST_GRID_PLANE_PUT = 34,
    TC_COST_GRID_RAY = 1900,
    TC_COST_GRID_PIECE = 200,
    TC_COST_GRID_TEX_COLUMN = 64,
    TC_COST_GRID_PANEL_TABLE = 72,
    TC_COST_GRID_PANEL_PROBE = 27,
    TC_COST_GRID_PANEL_HIT = 216,
    TC_COST_GRID_SEEN = 4,
    TC_COST_GRIDSPR_CALL = 2,
    TC_COST_GRIDSPR_ITEM = 12,
    TC_COST_GRIDSPR_COLUMN = 6,
    TC_COST_PAR_JOIN = 3960,
    TC_COST_DRAW_CALL = 1100,     /* added to each drawing call from Lua */
    TC_COST_AUDIO_IDLE_PERMILLE = 20,
    TC_COST_AUDIO_BUS_PERMILLE = 50, /* slowdown of the engine core while the audio task renders: both cores share the PSRAM bus */
    TC_COST_MESH3_FACE = 350, TC_COST_MESH3_VERTEX = 230, TC_COST_MESH3_QUEUED = 1160,
    TC_COST_DRAW3_TRI = 1838,
    TC_COST_DRAW3_ROW = 168,
    TC_COST_DRAW3_PIECE = 261,    /* draw3: a piece of up to 16 pixels with its own perspective */
    TC_COST_DRAW3_TESTED = 102,
    TC_COST_DRAW3_PIXEL = 17,
    TC_COST_DRAW3_BEFORE = 125,
    TC_COST_TERRAIN_SOLID = 37,
    TC_COST_DRAW3_SHOW_16THS = 62,
    TC_COST_GLOW_PIXEL = 12, TC_COST_LIGHT_CELL = 12, TC_COST_LIGHT_LAMP = 8,      /* glow: per pixel of the glow box. light: per 4 x 2 pixels, and per lamp for those pixels. */
    TC_COST_REFLECT_WORD = 10, TC_COST_SMEAR_WORD = 16,      /* reflect: per 4 pixels of the ground. smear: per 4 pixels, both passes, for half of the picture's pixels. */
    TC_COST_NATIVE_OP_NS = 6,     /* per wasm3 operation of a program that runs as machine code */
    TC_COST_PAR_PERMILLE = 1150,  /* time of the longer of two parallel parts relative to the same work on one core: the cores share the cache and the PSRAM bus */
    TC_COST_KBD_CALL = 60,
    TC_COST_TIMERS_PER_UNIT = 2
};
#define TC_FILL_UNITS(px) (((uint32_t)(px) + TC_FILL_PX_PER_UNIT - 1) / TC_FILL_PX_PER_UNIT)
#define TC_PAL_UNITS(mode, area) (((area) * (uint32_t)((mode) == 0 ? TC_COST_PAL_THRESHOLD_QUARTERS : (mode) == 1 ? TC_COST_PAL_TONES_QUARTERS : (mode) == 4 ? TC_COST_PAL_ATKINSON_QUARTERS : TC_COST_PAL_BAYER_QUARTERS) + 3) / 4)
#define TC_BLIT_ROT_UNITS(area, modes) (((area) * (uint32_t)(TC_COST_BLIT_ROT_QUARTERS + ((modes) ? TC_COST_BLIT_ROT_MODE_QUARTERS : 0)) + 3) / 4)
#endif
