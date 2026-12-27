#include <string.h>
#include "fx_part.h"
#include "arena.h"

static tc_pcg rng;
static int sh_amount, sh_total, sh_left, sh_dx, sh_dy;
static int fl_total, fl_left, fl_invert, frozen;
#define snap (tc_arena_blocks()->snap)
static int snap_bytes;
static int snap_w, snap_h;

uint32_t fx_rand(void) { return tc_pcg_next(&rng); }
int fx_rand_range(int lo, int hi) { return lo + (int)(fx_rand() % (uint32_t)(hi - lo + 1)); }

/* Integer sine (Bhaskara I approximation). The result is bit-identical on every target, unlike libm. */
int fx_sin(int a) {
    a &= 0xFFFF;
    int neg = a >= 0x8000;
    if (neg) a -= 0x8000;
    int64_t u = (int64_t)a * 2, p = u * (65536 - u) >> 16;
    int v = (int)((16 * p << 16) / (5 * 65536 - 4 * p));
    return neg ? -v : v;
}
int fx_cos(int a) { return fx_sin(a + 0x4000); }

int fx_scale(void) { return 65536 * 30 / tc_fps(); }
int fx_ticks(int frames30) { int n = (frames30 * tc_fps() + 15) / 30; return n < 1 ? 1 : n; }

int fx_bayer4(int x, int y) {
    static const uint8_t M[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    return M[(y & 3) * 4 + (x & 3)];
}

int fx_bayer8(int x, int y) {
    static const uint8_t M2[4] = {0, 2, 3, 1};
    return 4 * fx_bayer4(x, y) + M2[((y >> 2) & 1) * 2 + ((x >> 2) & 1)];
}

void fx_pen_begin(fx_pen *s, int ink) {
    s->color = tc.color; s->cam_x = tc.cam_x; s->cam_y = tc.cam_y; s->opaque = tc.opaque; s->font = tc.font;
    s->clip_x0 = tc.clip_x0; s->clip_y0 = tc.clip_y0; s->clip_x1 = tc.clip_x1; s->clip_y1 = tc.clip_y1;
    memcpy(s->pat, tc.pat, 8);
    memcpy(s->skip, tc.skip, 8);
    tc.color = ink ? 1 : 0;
    tc.opaque = 0;
    memset(tc.pat, 0xFF, 8);
    memset(tc.skip, 0, 8);
    tc_clip_reset();
}

void fx_pen_end(const fx_pen *s) {
    tc.color = s->color; tc.cam_x = s->cam_x; tc.cam_y = s->cam_y; tc.opaque = s->opaque; tc.font = s->font;
    tc.clip_x0 = s->clip_x0; tc.clip_y0 = s->clip_y0; tc.clip_x1 = s->clip_x1; tc.clip_y1 = s->clip_y1;
    memcpy(tc.pat, s->pat, 8);
    memcpy(tc.skip, s->skip, 8);
}

void tc_fx_clear(void) {
    tc_fx_restore();
    sh_left = sh_dx = sh_dy = fl_left = frozen = 0;
    fx_particles_reset();
    fx_popups_reset();
    tc_timer_clear();
    tc_fx_transition(-1, 0, 0, 0, TC_FX_TR_BOTH);
}

void tc_fx_reset(void) {
    tc_pcg_seed(&rng, 0xF0E5C0DEull, 7);
    snap_bytes = 0;
    tc_timer_reset();
    tc_fx_clear();
}

static void shake_pose(void) {
    int a = sh_left > 0 ? (sh_amount * sh_left + sh_total - 1) / sh_total : 0;
    sh_dx = a ? fx_rand_range(-a, a) : 0;
    sh_dy = a ? fx_rand_range(-a, a) : 0;
}

void tc_fx_shake(int amount, int frames) {
    if (amount < 1 || frames < 1) return;
    if (sh_left > 0 && (sh_amount * sh_left + sh_total - 1) / sh_total > amount) return;
    sh_amount = amount > 64 ? 64 : amount;
    sh_total = sh_left = frames > 120 ? 120 : frames;
    shake_pose();
}

int tc_fx_shake_offset(int *dx, int *dy) { *dx = sh_dx; *dy = sh_dy; return sh_left; }

void tc_fx_flash(int frames, int invert) {
    if (frames < 1) return;
    fl_total = fl_left = frames > 120 ? 120 : frames;
    fl_invert = invert;
}

void tc_fx_freeze(int frames) { if (frames > frozen) frozen = frames > 60 ? 60 : frames; }
int tc_fx_frozen(void) { return frozen; }

int tc_fx_update(void) {
    tc_fx_restore();
    if (sh_left > 0) { sh_left--; shake_pose(); }
    if (fl_left > 0) fl_left--;
    fx_transition_update();
    if (frozen > 0) { frozen--; return 1; }
    tc_timer_tick();
    fx_particles_update();
    fx_popups_update();
    return 0;
}

/* Effects draw on the frame buffer after draw(). Restore the saved copy before the program reads the frame again. */
void tc_fx_restore(void) {
    if (snap_bytes && snap_w == tc.w && snap_h == tc.h) memcpy(tc.fb, snap, (size_t)snap_bytes);
    snap_bytes = 0;
}

static void shift_x(int dx) {
    int d = dx < 0 ? -dx : dx, q = d >> 3, r = d & 7, n = tc.stride;
    for (int y = 0; y < tc.h; y++) {
        uint8_t *row = &tc.fb[y * n];
        if (dx > 0)
            for (int i = n - 1; i >= 0; i--) {
                int s = i - q;
                row[i] = (uint8_t)((s >= 0 ? row[s] >> r : 0) | (r && s >= 1 ? row[s - 1] << (8 - r) : 0));
            }
        else
            for (int i = 0; i < n; i++) {
                int s = i + q;
                row[i] = (uint8_t)((s < n ? row[s] << r : 0) | (r && s + 1 < n ? row[s + 1] >> (8 - r) : 0));
            }
    }
}

static void shift_y(int dy) {
    int d = dy < 0 ? -dy : dy;
    if (d >= tc.h) { memset(tc.fb, 0, (size_t)tc.stride * tc.h); return; }
    size_t keep = (size_t)tc.stride * (size_t)(tc.h - d), off = (size_t)tc.stride * d;
    if (dy > 0) { memmove(tc.fb + off, tc.fb, keep); memset(tc.fb, 0, off); }
    else { memmove(tc.fb, tc.fb + off, keep); memset(tc.fb + keep, 0, off); }
}

void fx_dither_level(int level64, int ink) {
    for (int y = 0; y < tc.h; y++) {
        uint8_t b = 0;
        for (int x = 0; x < 8; x++) if (fx_bayer8(x, y) < level64) b |= (uint8_t)(0x80 >> x);
        for (int i = 0; i < tc.stride; i++) { uint8_t *p = &tc.fb[y * tc.stride + i]; *p = ink ? (uint8_t)(*p | b) : (uint8_t)(*p & ~b); }
    }
    tc_chip_acc.pixels += (uint32_t)(tc.stride * tc.h);
}

void tc_fx_draw(void) {
    int manual = fx_particles_manual();
    int transition = tc_fx_transitioning(), shaken = sh_dx || sh_dy;
    if (!fx_active_world() && !fx_active_popups() && !transition && !shaken && fl_left <= 0) return;
    snap_bytes = tc.stride * tc.h;
    snap_w = tc.w;
    snap_h = tc.h;
    memcpy(snap, tc.fb, (size_t)snap_bytes);
    tc_chip_acc.pixels += (uint32_t)(snap_bytes / 2);
    fx_pen pen;
    fx_pen_begin(&pen, 1);
    if (!manual) { fx_particles_draw(); fx_popups_draw(); }
    fx_pen_end(&pen);
    if (transition) fx_transition_draw();
    if (shaken) {
        if (sh_dx) shift_x(sh_dx);
        if (sh_dy) shift_y(sh_dy);
        tc_chip_acc.pixels += (uint32_t)(snap_bytes);
    }
    if (fl_left > 0) {
        if (fl_invert) for (int i = 0; i < snap_bytes; i++) tc.fb[i] = (uint8_t)~tc.fb[i];
        else fx_dither_level(fl_left * 65 / fl_total, 1);
        tc_chip_acc.pixels += (uint32_t)snap_bytes;
    }
}
