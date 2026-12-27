#include "zx_keys.h"
#include "plat.h"

enum { OSK_COLS = 10, OSK_ROWS = 4, CODE_NONE = 255, HOLD = 5 };
static const uint8_t OSK[OSK_ROWS][OSK_COLS] = {
    { 15, 16, 17, 18, 19, 24, 23, 22, 21, 20 },
    { 10, 11, 12, 13, 14, 29, 28, 27, 26, 25 },
    { 5, 6, 7, 8, 9, 34, 33, 32, 31, 30 },
    { 0, 1, 2, 3, 4, 39, 38, 37, 36, 35 },
};
const char *zk_label(int code) {
    static const char *const L[40] = { "CAP", "Z", "X", "C", "V", "A", "S", "D", "F", "G", "Q", "W", "E", "R", "T", "1", "2", "3", "4", "5",
                                       "0", "9", "8", "7", "6", "P", "O", "I", "U", "Y", "ENT", "L", "K", "J", "H", "SPC", "SYM", "M", "N", "B" };
    return L[code];
}
static uint8_t map[9] = { CODE_NONE, CODE_NONE, CODE_NONE, CODE_NONE, CODE_NONE, CODE_NONE, CODE_NONE, CODE_NONE, CODE_NONE };
static uint8_t held[40];
static uint8_t latch_cap, latch_sym;
static int osk_on, osk_x, osk_y, script_t, script_n;
static const uint16_t *script;            /* quads: first frame, frames held, key code 1, key code 2 (255 none) */

void zk_set_map(const uint8_t *keys9) { for (int i = 0; i < 9; i++) map[i] = keys9[i]; }
void zk_script(const uint16_t *s, int n) { script = s; script_n = n; script_t = 0; }
int zk_osk_open(void) { return osk_on; }
int zk_osk_x(void) { return osk_x; }
int zk_osk_y(void) { return osk_y; }
int zk_osk_latched(int code) { return (code == 0 && latch_cap) || (code == 36 && latch_sym); }
int zk_osk_code(int x, int y) { return OSK[y][x]; }
void zk_osk_toggle(void) { osk_on ^= 1; }

static void press(int code) { if (code >= 0 && code < 40) zx.keys[code / 5] |= (uint8_t)(1 << (code % 5)); }
/* buttons[0..8]: LEFT RIGHT UP DOWN A B X Y START held. nav[0..4]: LEFT RIGHT UP DOWN A pressed this frame (on-screen keyboard). */
void zk_frame(const uint8_t *buttons, const uint8_t *nav) {
    for (int i = 0; i < 8; i++) zx.keys[i] = 0;
    zx.kemp = 0;
    if (osk_on) {
        if (nav[0]) osk_x = (osk_x + OSK_COLS - 1) % OSK_COLS;
        if (nav[1]) osk_x = (osk_x + 1) % OSK_COLS;
        if (nav[2]) osk_y = (osk_y + OSK_ROWS - 1) % OSK_ROWS;
        if (nav[3]) osk_y = (osk_y + 1) % OSK_ROWS;
        if (nav[4]) {
            int c = OSK[osk_y][osk_x];
            if (c == 0) latch_cap ^= 1; else if (c == 36) latch_sym ^= 1;
            else {
                held[c] = HOLD;
                if (latch_cap) held[0] = HOLD;
                if (latch_sym) held[36] = HOLD;
                latch_cap = latch_sym = 0;
            }
        }
    } else {
        zx.kemp = (uint8_t)(buttons[1] | buttons[0] << 1 | buttons[3] << 2 | buttons[2] << 3 | buttons[4] << 4);
        for (int i = 0; i < 9; i++) if (buttons[i] && map[i] != CODE_NONE) press(map[i]);
    }
    if (script) {
        script_t++;
        for (int i = 0; i + 3 < script_n; i += 4) {
            if (script_t >= script[i] && script_t < script[i] + script[i + 1]) { press((int)script[i + 2]); press((int)script[i + 3]); }
        }
    }
    for (int c = 0; c < 40; c++) if (held[c]) { press(c); held[c]--; }
    if (latch_cap) press(0);
    if (latch_sym) press(36);
}
