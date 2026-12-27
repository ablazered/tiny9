#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "tinyk.h"
#include "tc.h"

static uint32_t rng;
static uint32_t rn(void) { rng = rng * 1664525u + 1013904223u; return rng >> 8; }
static uint32_t pick(int *hold) {
    static const uint32_t extra[4] = {TC_BTN_X, TC_BTN_Y, TC_BTN_START, TC_BTN_SELECT};
    uint32_t r = rn(), m = 0;
    if (r & 1) m |= 1u << (rn() % 4);
    if (r & 2) m |= 1u << (4 + rn() % 2);
    if ((r & 12) == 12) m |= extra[rn() % 4];
    if ((r & 0x70) == 0x70) m = 0;
    *hold = (rn() & 3) == 0 ? 60 : 12;
    return m;
}
void input_random(uint32_t *masks, int frames, uint32_t seed) {
    rng = seed * 2654435761u + 12345u;
    int hold = 0, held = 0; uint32_t m = 0;
    for (int f = 0; f < frames; f++) {
        if (held >= hold) { m = pick(&hold); held = 0; }
        held++;
        if (!(masks[f] & (uint32_t)COVERED)) masks[f] = m | (uint32_t)COVERED;
    }
}
static uint32_t scripted(int f) {
    static const uint32_t dirs[4] = {TC_BTN_RIGHT, TC_BTN_LEFT, TC_BTN_UP, TC_BTN_DOWN};
    uint32_t m = dirs[(f / 25) % 4];
    if (f % 10 < 3) m |= TC_BTN_A;
    if (f % 30 >= 15 && f % 30 < 18) m |= TC_BTN_B;
    if (f < 3 || (f >= 60 && f < 63)) m = TC_BTN_START;
    if (f >= 100 && f < 103) m = TC_BTN_SELECT;
    if (f >= 150 && f < 190) m = TC_BTN_A | dirs[(f / 10) % 4];
    if (f >= 200 && f < 240) m = TC_BTN_B | dirs[(f / 20) % 4];
    if (f >= 250 && f < 280) m = TC_BTN_X | TC_BTN_Y;
    return m;
}
void input_sweep(uint32_t *masks, int frames, uint32_t seed) {
    rng = seed * 2654435761u + 12345u;
    int hold = 0, held = 0; uint32_t m = 0;
    int from = frames * 9 / 16, to = from + 300;
    for (int f = 0; f < frames; f++) {
        if (f < 35) m = f >= 8 && f < 11 ? TC_BTN_START : f >= 20 && f < 23 ? TC_BTN_A : f >= 32 && f < 35 ? TC_BTN_B : 0;
        else if (f >= from && f < to) m = scripted(f - from);
        else { if (held >= hold) { m = pick(&hold); held = 0; } held++; }
        masks[f] = m | (uint32_t)COVERED;
    }
}
