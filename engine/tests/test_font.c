#include <stdlib.h>
#include "test.h"

static const int CELL_W[TC_FONTS] = {6, 6, 8}, CELL_H[TC_FONTS] = {10, 12, 16};
static const uint32_t SYMBOLS[] = {0x2014, 0xAB, 0xBB, 0x2026, 0x2665, 0x2588, 0x25B2, 0x25BC, 0x25C4, 0x25BA, 0x2190, 0x2191, 0x2192, 0x2193,
                                   0x2605, 0x2500, 0x2502, 0x250C, 0x2510, 0x2514, 0x2518, 0x24B6, 0x24B7, 0x24CD, 0x24CE, 0x2715, 0x2261, 0x25D0};
enum { N_SYMBOLS = sizeof SYMBOLS / sizeof SYMBOLS[0] };
/* Must match EXTRA_RANGES in tools/mkfont.py. */
static const uint16_t EXTRA[][2] = {{0xA1, 0xAC}, {0xAE, 0xFF}, {0x100, 0x17F}, {0x218, 0x21B}, {0x386, 0x386}, {0x388, 0x38A}, {0x38C, 0x38C},
    {0x38E, 0x3A1}, {0x3A3, 0x3CE}, {0x402, 0x40C}, {0x40E, 0x40F}, {0x452, 0x45C}, {0x45E, 0x45F}, {0x490, 0x491}, {0x2013, 0x2013},
    {0x2018, 0x201E}, {0x2020, 0x2022}, {0x2030, 0x2030}, {0x2039, 0x203A}, {0x20AC, 0x20AC}, {0x2116, 0x2116}, {0x2122, 0x2122},
    {0x2660, 0x2660}, {0x2663, 0x2663}, {0x2666, 0x2666}, {0x266A, 0x266A}};
enum { N_EXTRA = sizeof EXTRA / sizeof EXTRA[0] };

static void utf8(uint32_t cp, char out[5]) {
    int n = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
    if (n == 1) out[0] = (char)cp;
    else {
        out[0] = (char)((0xF00 >> n) | (cp >> (6 * (n - 1))));
        for (int i = 1; i < n; i++) out[i] = (char)(0x80 | ((cp >> (6 * (n - 1 - i))) & 0x3F));
    }
    out[n] = 0;
}

static int shot(uint32_t cp, uint8_t px[16 * 8]) {
    char s[5];
    utf8(cp, s);
    memset(px, 0, 16 * 8);
    tc_cls(0); tc_color(1);
    CHECK_EQ(tc_text(s, 0, 0), tc_font_w());
    int ink = 0;
    for (int y = 0; y < tc_font_h(); y++)
        for (int x = 0; x < tc_font_w(); x++) ink += px[y * 8 + x] = (uint8_t)tc_pget(x, y);
    return ink;
}

static void test_cells(void) {
    for (int id = 0; id < TC_FONTS; id++) {
        int w = CELL_W[id];
        CHECK_EQ(tc_font(id), id);
        CHECK_EQ(tc_font_w(), w);
        CHECK_EQ(tc_font_h(), CELL_H[id]);
        CHECK_EQ(tc_text_width("Hello"), 5 * w);
        CHECK_EQ(tc_text_width("ab\ncde"), 3 * w);
        CHECK_EQ(tc_text_width("\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82"), 6 * w);
        CHECK_EQ(tc_text_width("\xE2\x92\xB6 \xE2\x99\xA5"), 3 * w);
        CHECK_EQ(tc_text_scaled("A", 0, 0, 3, 3), 3 * w);
        tc_cls(0); tc_color(1);
        tc_text_scaled("a\nb", 0, 0, 2, 2);
        long top = 0, bottom = 0;
        for (int y = 0; y < tc_height(); y++)
            for (int x = 0; x < 2 * w; x++) { if (y < 2 * CELL_H[id]) top += tc_pget(x, y); else bottom += tc_pget(x, y); }
        CHECK(top > 0 && bottom > 0);
    }
    tc_font(0);
}

static void test_switching(void) {
    tc_set_scale(1);
    CHECK_EQ(tc_font(0), 0);
    CHECK_EQ(tc_font(-1), 0);
    CHECK_EQ(tc_font(2), 2);
    CHECK_EQ(tc_font(3), 2);
    CHECK_EQ(tc_font(-1), 2);
    CHECK_EQ(tc_font(1000), 2);
    CHECK_EQ(tc_text("A", 0, 0), 8);
    tc_set_scale(1);
    CHECK_EQ(tc_font(-1), 0);
    CHECK_EQ(tc_text("A", 0, 0), 6);
    tc_font(1);
    tc_set_screen(200, 120);
    CHECK_EQ(tc_font(-1), 0);
    tc_set_scale(1);
}

static void test_coverage(void) {
    for (int id = 0; id < TC_FONTS; id++) {
        tc_font(id);
        uint8_t q[16 * 8], g[16 * 8];
        CHECK(shot('?', q) > 0);
        int cps[1 + 0x7E - 0x21 + 66 + N_SYMBOLS], n = 0;
        for (uint32_t cp = 0x21; cp <= 0x7E; cp++) cps[n++] = (int)cp;
        for (uint32_t cp = 0x410; cp <= 0x44F; cp++) cps[n++] = (int)cp;
        cps[n++] = 0x401; cps[n++] = 0x451;
        for (int i = 0; i < N_SYMBOLS; i++) cps[n++] = (int)SYMBOLS[i];
        for (int i = 0; i < N_EXTRA; i++)
            for (int cp = EXTRA[i][0]; cp <= EXTRA[i][1]; cp++) {
                int ink = shot((uint32_t)cp, g);
                if (!ink || !memcmp(g, q, sizeof g)) printf("font %d: U+%04X is blank or the fallback\n", id, cp);
                CHECK(ink > 0 && memcmp(g, q, sizeof g) != 0);
            }
        for (int i = 0; i < n; i++) {
            int ink = shot((uint32_t)cps[i], g);
            if (!ink) printf("font %d: U+%04X draws nothing\n", id, cps[i]);
            CHECK(ink > 0);
            if (cps[i] != '?' && !memcmp(g, q, sizeof g)) printf("font %d: U+%04X is the fallback\n", id, cps[i]);
            if (cps[i] != '?') CHECK(memcmp(g, q, sizeof g) != 0);
        }
        CHECK(shot(' ', g) == 0);
        CHECK(shot(0xA0, g) == 0);
        static const uint32_t NO_GLYPH[] = {0x0E01, 0x0530, 0x0900, 0x1F600, 0x1F4A9};
        for (int i = 0; i < 5; i++) {
            shot(NO_GLYPH[i], g);
            CHECK(memcmp(g, q, sizeof g) == 0);
        }
        CHECK_EQ(tc_text_width("\xFF\xFE"), 2 * CELL_W[id]);
    }
    tc_font(0);
}

static int row_ink(const uint8_t *g, int r) { return g[r] != 0; }

/* Font 1 is Terminus, and the design changes checked here include its Russian в д и. */
static void test_signature(void) {
    static const uint8_t SLASH_TOP[TC_FONTS] = {3, 4, 6};
    static const uint8_t SLASH[TC_FONTS][3] = {{0x98, 0xA8, 0xC8}, {0x98, 0xA8, 0xC8}, {0xCE, 0xD6, 0xE6}};
    for (int id = 0; id < TC_FONTS; id++) {
        tc_font(id);
        const uint8_t *z = tc_glyph('0');
        for (int i = 0; i < 3; i++) CHECK_EQ(z[SLASH_TOP[id] + i], SLASH[id][i]);
        CHECK(memcmp(z, tc_glyph('O'), (size_t)tc_font_h()) != 0);
        const uint8_t *b[4] = {tc_glyph(0x24B6), tc_glyph(0x24B7), tc_glyph(0x24CD), tc_glyph(0x24CE)};
        for (int i = 0; i < 4; i++)
            for (int j = i + 1; j < 4; j++) CHECK(memcmp(b[i], b[j], (size_t)tc_font_h()) != 0);
    }
    tc_font(1);
    CHECK(row_ink(tc_glyph(0x434), 10));
    CHECK_EQ(tc_glyph(0x432)[4], 0xF0);
    CHECK_EQ(tc_glyph(0x438)[5], 0x98);
    tc_font(0);
}

void test_font(void) {
    tc_set_scale(1);
    test_cells();
    test_switching();
    test_coverage();
    test_signature();
}

void dump_font(const char *path, int id) {
    tc_set_scale(1);
    tc_font(id);
    tc_cls(0); tc_color(1);
    int cw = tc_font_w() + 2, ch = tc_font_h() + 2, cols = tc_width() / cw, n = 0;
    for (uint32_t cp = 0x20; cp <= 0x451; cp++) {
        if (cp == 0x7F) cp = 0x401;
        if (cp == 0x402) cp = 0x410;
        if (cp == 0x450) cp = 0x451;
        char s[5];
        utf8(cp, s);
        tc_text(s, 1 + (n % cols) * cw, 1 + (n / cols) * ch);
        n++;
    }
    for (int i = 0; i < N_SYMBOLS; i++, n++) {
        char s[5];
        utf8(SYMBOLS[i], s);
        tc_text(s, 1 + (n % cols) * cw, 1 + (n / cols) * ch);
    }
    int y = 1 + (n / cols + 2) * ch;
    tc_text("Press \xE2\x92\xB6 to start  0123456789", 2, y);
    tc_text("\xD0\x99\xD0\xB5\xD0\xB6 \xD1\x81\xD1\x8A\xD0\xB5\xD1\x88\xD1\x8C \xD0\xB5\xD1\x89\xD1\x91 \xD1\x8D\xD1\x82\xD0\xB8\xD1\x85 "
            "\xD1\x84\xD1\x80\xD0\xB0\xD0\xBD\xD1\x86\xD1\x83\xD0\xB7\xD1\x81\xD0\xBA\xD0\xB8\xD1\x85 \xD0\xB1\xD1\x83\xD0\xBB\xD0\xBE\xD0\xBA, \xD0\xB6\xD1\x83\xD0\xB9 \xD1\x87\xD0\xB0\xD1\x8E", 2, y + ch);
    uint8_t *buf = malloc(tc_phys_bytes());
    tc_present(buf);
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(buf, 1, tc_phys_bytes(), f); fclose(f); }
    free(buf);
    tc_font(0);
}
