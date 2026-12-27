#ifndef TC_STATE_H
#define TC_STATE_H
#include <stdint.h>
#include "tc.h"
#include "tones.h"

/* The libc subset that the core uses. libc provides these functions in a native build, mem.c in a freestanding build. */
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);

typedef struct {
    int scale, w, h, stride;
    int color, cam_x, cam_y;
    int clip_x0, clip_y0, clip_x1, clip_y1;
    uint8_t pat[8];
    uint8_t skip[8];
    uint8_t border[8];   /* 8x8 pattern around a screen smaller than the display. A set bit is ink. Anchored to the physical display. */
    int opaque;
    int font;
    int text_step;       /* Glyph advance in px (textstep), 0 = the width of the font */
    int icons;
    int dither;          /* 0..16: the number of cells of the 4x4 Bayer matrix that let a pixel through, 16 = every pixel */
    int drawmode;
    int outline;
    int ring;
    int plain;           /* 1 while dither is 16, drawmode is ink and drawing goes to the screen bits. Pixel writers then skip dither and drawmode. */
    uint8_t *fbp;        /* Drawing writes and pget reads here: fb, or the bits plane of a target sheet (target) */
    uint8_t *maskp;      /* The mask plane of the target sheet, NULL on the screen. Every pixel written is opaque. */
#ifdef TC_TRUE_TONES
    uint8_t *over;       /* The mask plane of the screen, NULL while the player has Real colors off */
#endif
    uint8_t *gp;         /* Gray canvas, one byte per pixel, or NULL. With a canvas, screen drawing goes to the canvas. */
    int gstride, tone, mark;   /* Row stride of gp. Gray of ink, 0..127. mark is 128 while mark() is on, else 0. */
    struct { int w, h, stride, cam_x, cam_y, clip_x0, clip_y0, clip_x1, clip_y1; } on_screen;
    uint8_t *fb;         /* Frame buffer of the display, 4-byte aligned. Last member, so that help.inc can save everything before it. */
} tc_state_t;

extern tc_state_t tc;
extern uint32_t tc_cls_epoch;                /* Count of tc_cls calls, never reset, not even for a new program. Column depth data is valid only in the epoch of its write. */

enum { TC_DRAW_INK, TC_DRAW_XOR, TC_DRAW_PAPER };   /* ink: as the call says. xor: pixels that would become ink are toggled, others stay. paper: every touched pixel becomes paper. */
static const uint8_t tc_bayer4[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
static inline int tc_dither_pass(int x, int y) { return tc.dither >= 16 || tc_bayer4[y & 3][x & 3] < tc.dither; }
static inline int tc_on_gray(void) { return tc.gp && tc.fbp == tc.fb; }
static inline int tc_gray_paper(void) { return tc.tone < 64 ? 127 : 0; }
static inline void tc_gray_put(uint8_t *d, int v) {
    const int was = *d & 127;
    if (tc.drawmode == TC_DRAW_XOR) v = 127 - was; else if (tc.drawmode == TC_DRAW_PAPER) v = tc_gray_paper();
    *d = tc.dither >= 16 ? (uint8_t)(v | tc.mark) : (uint8_t)((*d & 128) | (was * (16 - tc.dither) + v * tc.dither + 8) >> 4);
}
void tc_gray_bits(int x, int y, unsigned ink, unsigned paper);      /* Draws 8 pixels of row y from x. Set bits must be on screen. Ink pixels take tc.tone, paper pixels take tc_gray_paper(). */
static inline void tc_swap_ink(int *was) { if (tc_on_gray()) { *was = tc.tone; tc.tone = tc_gray_paper(); } else tc.color = !tc.color; }
static inline void tc_swap_back(int was) { if (tc_on_gray()) tc.tone = was; else tc.color = !tc.color; }
static inline void tc_modes(int dither, int drawmode) {   /* Change dither and drawmode only through this function, so that tc.plain stays correct. */
    tc.dither = dither; tc.drawmode = drawmode;
    tc.plain = dither >= 16 && drawmode == TC_DRAW_INK && !tc.maskp && !tc.gp;
}
static inline uint8_t tc_dither_byte(int y) {
    unsigned n = 0;
    if (tc.dither >= 16 || tc_on_gray()) return 0xFF;
    for (int i = 0; i < 4; i++) if (tc_bayer4[y & 3][i] < tc.dither) n |= 8u >> i;
    return (uint8_t)(n << 4 | n);
}
static inline void tc_surface_end(void) {
    if (!tc.fbp || tc.fbp == tc.fb) return;
    tc.w = tc.on_screen.w; tc.h = tc.on_screen.h; tc.stride = tc.on_screen.stride;
    tc.cam_x = tc.on_screen.cam_x; tc.cam_y = tc.on_screen.cam_y;
    tc.clip_x0 = tc.on_screen.clip_x0; tc.clip_y0 = tc.on_screen.clip_y0; tc.clip_x1 = tc.on_screen.clip_x1; tc.clip_y1 = tc.on_screen.clip_y1;
    tc.fbp = tc.fb;
    tc.maskp = TC_OVER;
    tc_modes(tc.dither, tc.drawmode);
}
static inline void tc_surface_begin(uint8_t *bits, uint8_t *mask, int w, int h, int stride) {
    tc_surface_end();
    tc.on_screen.w = tc.w; tc.on_screen.h = tc.h; tc.on_screen.stride = tc.stride;
    tc.on_screen.cam_x = tc.cam_x; tc.on_screen.cam_y = tc.cam_y;
    tc.on_screen.clip_x0 = tc.clip_x0; tc.on_screen.clip_y0 = tc.clip_y0; tc.on_screen.clip_x1 = tc.clip_x1; tc.on_screen.clip_y1 = tc.clip_y1;
    tc.fbp = bits; tc.maskp = mask;
    tc_modes(tc.dither, tc.drawmode);
    tc.w = w; tc.h = h; tc.stride = stride;
    tc.cam_x = tc.cam_y = 0;
    tc.clip_x0 = tc.clip_y0 = 0; tc.clip_x1 = w; tc.clip_y1 = h;
}

#define TC_OUTLINE_RING(CALL) do { \
    if (tc.outline && !tc.ring && tc.drawmode == TC_DRAW_INK) { \
        static const int ring_[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}}; \
        tc.ring = 1; tc_modes(tc.dither, TC_DRAW_PAPER); \
        for (int k_ = 0; k_ < 4; k_++) { tc.cam_x -= ring_[k_][0]; tc.cam_y -= ring_[k_][1]; CALL; tc.cam_x += ring_[k_][0]; tc.cam_y += ring_[k_][1]; } \
        tc_modes(tc.dither, TC_DRAW_INK); tc.ring = 0; \
    } } while (0)

int tc_set_screen_phys(void);                /* Sets the logical screen to the whole physical display, hint zone included, for the system menu and the help screens. */
void tc_present_flip(uint8_t *phys, uint8_t flip);   /* tc_present with every physical bit XORed with flip (0x00 or 0xFF) */
void tc_put_screen(int sx, int sy, int c);
void tc_pixel_pat_screen(int sx, int sy);
void tc_put_run(int x0, int x1, int y, int c);   /* World coordinates: x0 <= x < x1 of row y in ink c, without pattern. Camera and clip apply. Pixels are counted as in tc_pset. */
void tc_put_bits(int x, int y, unsigned bits, int c);   /* Screen coordinates: the set bits of an 8-pixel row (bit 7 = pixel x) in ink c. Clip, dither and drawmode apply. The caller counts pixels. */
void tc_span_rows(int x0, int x1, int y0, int y1);   /* Screen pixels x0 <= x < x1, y0 <= y < y1, painted with the current fill. The caller clips. */
void tc_audio_pump(void);
void tc_input_latch(void);
void tc_input_set_used(uint32_t mask);
void tc_input_swallow(void);                 /* hide every button from the game until all are released */
int tc_input_chord_ms(uint32_t now_ms);      /* ms START+SELECT have been down together, or -1 */
void tc_input_menu_begin(void);              /* Buttons that are held do not count as new presses. */
uint32_t tc_input_menu_pressed(void);
int tc_input_menu_ms(uint32_t now_ms);        /* ms MENU has been down alone, or -1 (the press belongs to a chord or a long hold, or the menu is open) */
void tc_input_menu_cancel(void);
uint32_t tc_input_presses(void);             /* the number of button presses (MENU too) the host has reported: a change means a new press */
int tc_input_any_down(void);
uint32_t tc_input_chord_take(uint32_t now_ms);   /* Due TC_BTN_* chord actions: MENU + button. UP and DOWN repeat. */
void tc_input_chord_reset(void);
void tc_audio_pause(int on);                 /* silent output, voices and queued notes untouched */
void tc_audio_set_gain(int tenths);
void tc_audio_set_cap(int pm);               /* Output level at volume 10, 0..1000 per mille of full scale: the board's audio.max_db, or less on a low battery. */
void tc_audio_set_class_gain(int music_tenths, int sfx_tenths);

#endif
