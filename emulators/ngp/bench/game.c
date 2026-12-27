/* Built-in board benchmark with automatic button presses. NO_PICTURE runs only the machine and its sound. */
#include "../ngp_prog.h"
#include "../plat.h"
#include "../../common/notes.h"

extern const uint8_t game_rom[];
extern const unsigned game_len;
int ng_rom_read(uint32_t at, uint8_t *to, int n) { (void)at; (void)to; (void)n; return -1; }
static unsigned n;
TC_EXPORT("init") void init(void) {
    p_set_fps(60);
    p_copy(ng_rom_buffer(), game_rom, game_len);
    if (ng_load(0, game_len)) printh(ng_error());
    scr_open(); snd_reset();
}
TC_EXPORT("update") void update(void) {
    static const uint8_t PAD[8] = { NG_A, 0, NG_LEFT | NG_A, NG_LEFT, NG_OPTION, 0, NG_RIGHT | NG_A, NG_RIGHT };
    static int on;
    if (!on) { on = ng_boot(); return; }
    n++;
    #ifdef NO_PICTURE
    ng_frame(n < 300 ? 0 : PAD[n >> 4 & 7], 0);
    snd_frame();
#else
    ng_frame(n < 300 ? 0 : PAD[n >> 4 & 7], 1);
    snd_frame();
#ifndef NO_SCREEN
    scr_picture();
#endif
#endif
}
TC_EXPORT("draw") void draw(void) {
    static unsigned shown;
#ifndef NO_PICTURE
#ifndef NO_SCREEN
    scr_draw(1);
#endif
#endif
    if (n - shown >= 300) { shown = n; printh("NGPGAME 300 updates"); }
}
