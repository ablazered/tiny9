#ifndef TC_FX_H
#define TC_FX_H
#include <stdint.h>
#include "tc.h"

enum { TC_FX_MAX_PARTICLES = 1024, TC_FX_MAX_POPUPS = 64, TC_FX_POPUP_TEXT = 63, TC_FX_PARTICLE_BYTES = 36 };
static inline int tc_fx_particle_cap_of(const tc_board *b) { return b->heap >= TC_MB(1) ? TC_FX_MAX_PARTICLES : 64; }
enum { TC_FX_PARTICLE_COST = 4 };   /* Cost in the chip model: pixel units per live particle and update, in addition to the drawn pixels. */

typedef struct {
    const char *kind;           /* NULL or "" = "sparks" */
    int n;
    /* The overrides apply per update at the game's frame rate. The default values of each kind are defined for 30 fps and scaled. */
    int speed;                  /* Speed of the fastest particle, 16.16 px per update. 0 = default of the kind. */
    int angle, spread;          /* Direction and cone width, 65536 per turn (0 right, 0x4000 up, 0x10000 all around). TC_FX_NOANGLE = default of the kind. */
    int gravity, friction;      /* 16.16 px/update^2. Friction is the 16.16 factor of the velocity kept per update. TC_FX_NOVAL = default of the kind. */
    int life, size;             /* Lifetime in updates, size in px (radius or side). 0 = default of the kind. */
    int w, h;
    int vx, vy;                 /* velocity added to every particle, 16.16 px per update */
    int shape, fade;            /* -1 = default of the kind. */
    int color;                 /* 0 = paper, any other value (including -1) = ink. */
    int screen;                 /* 1: drawn without the camera */
} tc_fx_opts;
enum { TC_FX_NOVAL = 0x7fffffff, TC_FX_NOANGLE = 0x7ffffffe };
enum { TC_FX_SHAPE_PIXEL, TC_FX_SHAPE_DOT, TC_FX_SHAPE_DISC, TC_FX_SHAPE_LINE, TC_FX_SHAPE_RECT };
enum { TC_FX_FADE_NONE, TC_FX_FADE_SHRINK, TC_FX_FADE_DITHER, TC_FX_FADE_BLINK };

void tc_fx_reset(void);
int tc_fx_update(void);                                  /* Call once per update frame, before the program's update. Returns 1 when the frame is frozen (hit-stop). */
void tc_fx_draw(void);                                   /* after the program's draw, before tc_present */
void tc_fx_restore(void);                                /* Restores the frame buffer (at the start of update and draw). Cheap when no effect was drawn. */
void tc_fx_clear(void);

void tc_fx_shake(int amount_px, int frames);
void tc_fx_flash(int frames, int invert);
void tc_fx_freeze(int frames);
int tc_fx_shake_offset(int *dx, int *dy);
int tc_fx_frozen(void);

int tc_fx_particle_cap(void);
int tc_fx_emit(const tc_fx_opts *e, int x, int y);       /* Returns the number of particles made, 0 for an unknown kind. */
int tc_fx_particle_count(void);
void tc_fx_particles(void);                              /* Draws particles and popups immediately with the current camera and clip. The automatic draw after draw() is then skipped. */
void tc_fx_weather(const char *kind, int rate_256);      /* "rain" or "snow" over the whole screen. rate_256 = particles per update * 256. NULL stops the weather. */
int tc_fx_particle_xy(int i, int *x, int *y);
int tc_fx_popup(const char *text, int x, int y, int frames, int scale);   /* Returns 0, or -1 when a chip without PSRAM has no memory left for the popups. */
int tc_fx_popup_count(void);

enum { TC_FX_WIPE_RIGHT, TC_FX_WIPE_LEFT, TC_FX_WIPE_DOWN, TC_FX_WIPE_UP, TC_FX_FADE, TC_FX_DISSOLVE, TC_FX_IRIS, TC_FX_BLINDS, TC_FX_KINDS };
int tc_fx_transition_kind(const char *name);
enum { TC_FX_TR_BOTH, TC_FX_TR_COVER, TC_FX_TR_UNCOVER };
void tc_fx_transition(int kind, int frames, int cx, int cy, int phase);   /* BOTH covers the screen and then uncovers it, each in half of `frames`. COVER keeps the screen covered until the next transition. UNCOVER starts with the screen covered. */
int tc_fx_transitioning(void);
int tc_fx_transition_mid(void);                          /* Returns 1 once, when the screen is covered. */

enum { TC_TIMERS = 512, TC_TIMER_BYTES = 16 };
int tc_timer_start(int frames, int repeat);              /* Returns a handle (> 0), or 0 when all TC_TIMERS are in use or there is no memory for the table. A frames value below 1 counts as 1. */
int tc_timer_next(void);                                 /* Returns the handle of an expired timer (lowest slot first) once per expiry, else 0. An expired one-shot timer is then removed. */
void tc_timer_cancel(int handle);
void tc_timer_clear(void);
void tc_timer_reset(void);
void tc_timer_tick(void);                                /* once per update frame that is not frozen */

/* Easing functions of the easings.net set, by name. Case, underscores and the "ease" prefix are ignored. */
int tc_ease_id(const char *name);
float tc_ease_at(int id, float t);
struct lua_State;
void tc_fx_open(struct lua_State *L);
#endif
