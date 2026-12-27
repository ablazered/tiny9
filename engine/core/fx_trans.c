/* Screen transitions: cover the frame with ink, then uncover it, so the game can switch state unseen at the middle (tc_fx_transition_mid). */
#include <string.h>
#include "fx_part.h"

enum { BAND = 16, BLOCK = 8, BAR = 20 };
static TC_STATE int kind = -1, total, age, mid_pending, cx, cy, phase;

static const char *const NAMES[TC_FX_KINDS] = {"wipe_right", "wipe_left", "wipe_down", "wipe_up", "fade", "dissolve", "iris", "blinds"};

int tc_fx_transition_kind(const char *name) {
    if (!name) return -1;
    if (!strcmp(name, "wipe")) return TC_FX_WIPE_RIGHT;
    for (int i = 0; i < TC_FX_KINDS; i++) if (!strcmp(NAMES[i], name)) return i;
    return -1;
}

void tc_fx_transition(int k, int frames, int x, int y, int ph) {
    kind = k;
    phase = ph;
    total = frames < (ph == TC_FX_TR_BOTH ? 2 : 1) ? (ph == TC_FX_TR_BOTH ? 2 : 1) : frames > 600 ? 600 : frames;
    age = 0;
    mid_pending = 0;
    cx = x;
    cy = y;
}

int tc_fx_transitioning(void) { return kind >= 0; }
int tc_fx_transition_mid(void) { int m = mid_pending; mid_pending = 0; return m; }

void fx_transition_update(void) {
    if (kind < 0) return;
    if (phase == TC_FX_TR_COVER) {
        if (age < total && ++age == total) mid_pending = 1;
        return;
    }
    age++;
    if (phase == TC_FX_TR_BOTH && age == total / 2) mid_pending = 1;
    if (age >= total) kind = -1;
}

static int cover(void) {
    if (phase == TC_FX_TR_COVER) return age * 256 / total;
    if (phase == TC_FX_TR_UNCOVER) return (total - age) * 256 / total;
    int half = total / 2;
    return age <= half ? age * 256 / half : (total - age) * 256 / (total - half);
}

static void ink_span(int y, int x0, int x1) {
    if (x0 < 0) x0 = 0;
    if (x1 > tc.w) x1 = tc.w;
    if (x0 >= x1) return;
    uint8_t *row = &tc.fb[y * tc.stride];
    int b0 = x0 >> 3, b1 = (x1 - 1) >> 3;
    uint8_t m0 = (uint8_t)(0xFF >> (x0 & 7)), m1 = (uint8_t)(0xFF << (7 - ((x1 - 1) & 7)));
    if (b0 == b1) row[b0] |= (uint8_t)(m0 & m1);
    else { row[b0] |= m0; memset(row + b0 + 1, 0xFF, (size_t)(b1 - b0 - 1)); row[b1] |= m1; }
}

static void ink_px(int x, int y) { tc.fb[y * tc.stride + (x >> 3)] |= (uint8_t)(0x80 >> (x & 7)); }

static int isqrt(int v) { int r = 0; while ((r + 1) * (r + 1) <= v) r++; return r; }

static void wipe(int vertical, int reverse, int p) {
    int len = vertical ? tc.h : tc.w, edge = p * (len + BAND) / 256;
    for (int c = 0; c < len; c++) {
        int d = edge - (reverse ? len - 1 - c : c);
        int level = d >= BAND ? 65 : d <= 0 ? 0 : d * 64 / BAND;
        if (!level) continue;
        if (vertical) {
            if (level == 65) ink_span(c, 0, tc.w);
            else for (int x = 0; x < tc.w; x++) if (fx_bayer8(x, c) < level) ink_px(x, c);
        } else for (int y = 0; y < tc.h; y++) if (level == 65 || fx_bayer8(c, y) < level) ink_px(c, y);
    }
}

static void iris(int p) {
    int dx = cx > tc.w - cx ? cx : tc.w - cx, dy = cy > tc.h - cy ? cy : tc.h - cy;
    int rmax = isqrt(dx * dx + dy * dy) + 1, r = rmax * (256 - p) / 256;
    for (int y = 0; y < tc.h; y++) {
        int v = r * r - (y - cy) * (y - cy);
        if (v < 0) { ink_span(y, 0, tc.w); continue; }
        int w = isqrt(v);
        ink_span(y, 0, cx - w);
        ink_span(y, cx + w + 1, tc.w);
    }
}

static void dissolve(int p) {
    int level = p * 65 / 256;
    for (int by = 0; by * BLOCK < tc.h; by++)
        for (int bx = 0; bx * BLOCK < tc.w; bx++) {
            uint32_t h = ((uint32_t)bx * 0x9E3779B1u) ^ ((uint32_t)by * 0x85EBCA6Bu);
            h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12;
            if ((int)(h & 63) >= level) continue;
            for (int y = by * BLOCK; y < by * BLOCK + BLOCK && y < tc.h; y++) ink_span(y, bx * BLOCK, bx * BLOCK + BLOCK);
        }
}

void fx_transition_draw(void) {
    int p = cover();
    if (p <= 0) return;
    if (p >= 256) { for (int y = 0; y < tc.h; y++) ink_span(y, 0, tc.w); tc_chip_acc.pixels += (uint32_t)(tc.stride * tc.h); return; }
    switch (kind) {
    case TC_FX_WIPE_RIGHT: wipe(0, 0, p); break;
    case TC_FX_WIPE_LEFT: wipe(0, 1, p); break;
    case TC_FX_WIPE_DOWN: wipe(1, 0, p); break;
    case TC_FX_WIPE_UP: wipe(1, 1, p); break;
    case TC_FX_FADE: fx_dither_level(p * 65 / 256, 1); break;
    case TC_FX_DISSOLVE: dissolve(p); break;
    case TC_FX_IRIS: iris(p); break;
    default:
        for (int y = 0; y < tc.h; y++) if (y % BAR < p * BAR / 256) ink_span(y, 0, tc.w);
    }
    tc_chip_acc.pixels += (uint32_t)(tc.stride * tc.h);
}
