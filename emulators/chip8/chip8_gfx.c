/* Display planes (font, clear, scroll, sprites) follow Octo semantics (Octo js/emulator.js). */
#include "chip8.h"
#include "plat.h"

chip8_m c8;

static const uint8_t SMALL_FONT[80] = {
    0xF0, 0x90, 0x90, 0x90, 0xF0, 0x20, 0x60, 0x20, 0x20, 0x70, 0xF0, 0x10, 0xF0, 0x80, 0xF0, 0xF0,
    0x10, 0xF0, 0x10, 0xF0, 0x90, 0x90, 0xF0, 0x10, 0x10, 0xF0, 0x80, 0xF0, 0x10, 0xF0, 0xF0, 0x80,
    0xF0, 0x90, 0xF0, 0xF0, 0x10, 0x20, 0x40, 0x40, 0xF0, 0x90, 0xF0, 0x90, 0xF0, 0xF0, 0x90, 0xF0,
    0x10, 0xF0, 0xF0, 0x90, 0xF0, 0x90, 0x90, 0xE0, 0x90, 0xE0, 0x90, 0xE0, 0xF0, 0x80, 0x80, 0x80,
    0xF0, 0xE0, 0x90, 0x90, 0x90, 0xE0, 0xF0, 0x80, 0xF0, 0x80, 0xF0, 0xF0, 0x80, 0xF0, 0x80, 0x80,
};

/* The last column of each big font glyph is cleared to separate neighboring glyphs at 8 px spacing. */
void c8_font_init(void) {
    p_copy(c8.ram, SMALL_FONT, sizeof SMALL_FONT);
    for (int g = 0; g < 16; g++)
        for (int r = 0; r < 5; r++) {
            int b = SMALL_FONT[g * 5 + r] >> 4, d = 0;
            for (int c = 0; c < 4; c++)
                if (b & (8 >> c)) d |= 3 << (6 - 2 * c);
            c8.ram[80 + g * 10 + r * 2] = c8.ram[80 + g * 10 + r * 2 + 1] = (uint8_t)(d & 0xFE);
        }
}

static int cols(void) { return c8.hires ? 128 : 64; }
static int rows(void) { return c8.hires ? 64 : 32; }

void c8_clear(void) {
    int n = cols() * rows();
    for (int z = 0; z < n; z++) c8.px[z] &= (uint8_t)~c8.plane;
    c8.dirty = 1;
}

void c8_set_hires(int on) {
    c8.hires = (uint8_t)on;
    p_zero(c8.px, sizeof c8.px);
    c8.dirty = 1;
}

void c8_scroll(int dx, int dy) {
    int w = cols(), h = rows(), pm = c8.plane, rev = dy > 0 || (dy == 0 && dx > 0);
    for (int k = 0; k < w * h; k++) {
        int z = rev ? w * h - 1 - k : k, x = z % w, y = z / w, sx = x - dx, sy = y - dy;
        int src = (sx >= 0 && sx < w && sy >= 0 && sy < h) ? c8.px[sy * w + sx] : 0;
        c8.px[z] = (uint8_t)((c8.px[z] & ~pm) | (src & pm));
    }
    c8.dirty = 1;
}

/* With plane 3, the sprite data holds the rows for plane 1, followed by the rows for plane 2. */
void c8_sprite(int x, int y, int n) {
    int w = cols(), h = rows(), i = c8.i, clip = (c8.q.flags & C8_Q_CLIP) != 0;
    int sx = x % w, sy = y % h, cw = n ? 8 : 16, ch = n ? n : 16;
    c8.v[15] = 0;
    for (int layer = 0; layer < 2; layer++) {
        if (!(c8.plane & (1 << layer))) continue;
        for (int a = 0; a < ch; a++)
            for (int b = 0; b < cw; b++) {
                if (clip && (sx + b >= w || sy + a >= h)) continue;
                int byte = c8.ram[(i + (n ? a : a * 2 + (b > 7))) & 0xFFFF];
                if (!((byte >> (7 - (b & 7))) & 1)) continue;
                uint8_t *p = &c8.px[((sy + a) % h) * w + (sx + b) % w];
                if (*p & (1 << layer)) c8.v[15] = 1;
                *p ^= (uint8_t)(1 << layer);
            }
        i += n ? n : 32;
    }
    c8.dirty = 1;
}
