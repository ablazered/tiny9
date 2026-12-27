/* Fixed point 16.16. Kind values are for 30 fps (px per frame, frames) and are scaled to the frame rate of the game. */
#include <string.h>
#include "fx_part.h"
#include "arena.h"

#define F16(x) ((int)((x) * 65536 + ((x) < 0 ? -0.5 : 0.5)))
enum { FL_WOBBLE = 1, FL_SCREEN = 2 };

typedef struct {
    const char *name;
    int n, smin, smax, angle, spread, gravity, friction, lmin, lmax, size0, size1;
    uint8_t shape, fade, flags;
} kind;

static const kind KINDS[] = {
    /* name       n   speed (px/frame)      angle(turn)  spread       gravity    friction    life         size     shape               fade                 flags */
    {"explosion", 24, F16(1.0), F16(5.0),   0,           0x10000,     F16(0.06), F16(0.90),  10, 24,      3, 0,   TC_FX_SHAPE_DISC,  TC_FX_FADE_SHRINK,  0},
    {"sparks",    12, F16(2.0), F16(6.0),   0x4000,      0x8000,      F16(0.30), F16(0.95),   6, 14,      2, 2,   TC_FX_SHAPE_LINE,  TC_FX_FADE_BLINK,   0},
    {"dust",       6, F16(0.3), F16(1.2),   0x4000,      0x8000,      F16(-0.02),F16(0.90),  12, 22,      1, 3,   TC_FX_SHAPE_DISC,  TC_FX_FADE_DITHER,  0},
    {"smoke",      3, F16(0.2), F16(0.6),   0x4000,      F16(0.12),   F16(-0.04),F16(0.97),  24, 44,      2, 6,   TC_FX_SHAPE_DISC,  TC_FX_FADE_DITHER,  0},
    {"debris",     8, F16(1.5), F16(4.5),   0x4000,      F16(0.60),   F16(0.40), F16(0.99),  20, 40,      2, 2,   TC_FX_SHAPE_RECT,  TC_FX_FADE_BLINK,   0},
    {"confetti",  30, F16(1.0), F16(5.0),   0x4000,      F16(0.40),   F16(0.10), F16(0.93),  40, 70,      2, 2,   TC_FX_SHAPE_DOT,   TC_FX_FADE_BLINK,   FL_WOBBLE},
    {"trail",      1, 0,        0,          0,           0,           0,         F16(1.0),    8, 12,      3, 0,   TC_FX_SHAPE_DISC,  TC_FX_FADE_SHRINK,  0},
    {"rain",       1, F16(7.0), F16(9.0),   0xC000,      F16(0.02),   0,         F16(1.0),   30, 30,      1, 1,   TC_FX_SHAPE_LINE,  TC_FX_FADE_NONE,    0},
    {"snow",       1, F16(1.0), F16(2.0),   0xC000,      F16(0.20),   0,         F16(1.0),  120,180,      2, 2,   TC_FX_SHAPE_DOT,   TC_FX_FADE_NONE,    FL_WOBBLE},
};
enum { KINDS_N = (int)(sizeof KINDS / sizeof KINDS[0]), K_RAIN = 7, K_SNOW = 8 };

typedef struct { int x, y, vx, vy, g, friction; uint16_t life, maxlife, phase; uint8_t shape, fade, size0, size1, flags, color; } particle;
_Static_assert(sizeof(particle) == TC_FX_PARTICLE_BYTES, "arena.h sizes the pool's lease by TC_FX_PARTICLE_BYTES");
#define pool ((particle *)tc_arena_leased(TC_LEASE_PARTICLES))   /* Leased from the arena by the first particle of a program and returned when the program ends. NULL before that. */
static int cursor, live, manual;
static int hi;                            /* All slots from hi on are free, so scans of the pool stop there. */
static struct { int kind, rate, acc; } weather;

int tc_fx_particle_cap(void) { return tc_fx_particle_cap_of(tc_board_now()); }
int tc_fx_particle_count(void) { return pool ? live : 0; }
void fx_particles_reset(void) { if (pool) memset(pool, 0, (size_t)tc_fx_particle_cap() * sizeof(particle)); cursor = live = manual = hi = 0; weather.kind = -1; weather.rate = weather.acc = 0; }
int fx_active_world(void) { return pool && live > 0; }
static int lease_pool(void) {
    const int had = pool != NULL;
    if (!tc_arena_lease(TC_LEASE_PARTICLES)) return 0;
    if (!had) cursor = live = hi = 0;
    return 1;
}

static int isqrt64(uint64_t v) { uint64_t r = 0, b = 1ull << 62; while (b > v) b >>= 2; for (; b; b >>= 2) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; } return (int)r; }
static int mul16(int a, int b) { return (int)(((int64_t)a * b) >> 16); }

static const kind *find_kind(const char *name) {
    if (!name || !*name) name = "sparks";
    for (int i = 0; i < KINDS_N; i++) if (!strcmp(KINDS[i].name, name)) return &KINDS[i];
    return NULL;
}

static particle *slot(void) {
    int cap = tc_fx_particle_cap();
    for (int j = 0; j < cap; j++)
        if (!pool[j].life) { if (j + 1 > hi) hi = j + 1; return &pool[j]; }
    particle *p = &pool[cursor];
    cursor = (cursor + 1) % cap;
    live--;
    return p;
}

/* Overrides from the caller are per update at the frame rate of the game and are not scaled. */
static void spawn(const kind *k, const tc_fx_opts *e, int x, int y, int ticks) {
    int scale = fx_scale();
    int smax = e->speed ? e->speed : mul16(k->smax, scale), smin = e->speed ? (int)((int64_t)k->smin * e->speed / (k->smax ? k->smax : 1)) : mul16(k->smin, scale);
    int angle = e->angle == TC_FX_NOANGLE ? k->angle : e->angle, spread = e->spread == TC_FX_NOANGLE ? k->spread : e->spread;
    int a = angle + (spread >= 0x10000 ? (int)(fx_rand() & 0xFFFF) : (fx_rand_range(0, 0xFFFF) - 0x8000) * (spread >> 4) / (0x10000 >> 4));
    int speed = smin + (int)((int64_t)(smax - smin) * (fx_rand() & 0xFFFF) >> 16);
    particle *p = slot();
    p->x = x * 65536 + (e->w > 0 ? fx_rand_range(0, e->w) * 65536 : 0);
    p->y = y * 65536 + (e->h > 0 ? fx_rand_range(0, e->h) * 65536 : 0);
    p->vx = mul16(fx_cos(a), speed) + e->vx;
    p->vy = -mul16(fx_sin(a), speed) + e->vy;
    p->g = e->gravity == TC_FX_NOVAL ? mul16(mul16(k->gravity, scale), scale) : e->gravity;
    p->friction = e->friction != TC_FX_NOVAL ? e->friction : scale == 65536 ? k->friction : isqrt64((uint64_t)k->friction << 16);
    p->life = p->maxlife = (uint16_t)(ticks > 65535 ? 65535 : ticks);
    p->phase = (uint16_t)fx_rand();
    int size = e->size ? e->size : k->size0;
    p->size0 = (uint8_t)size;
    p->size1 = (uint8_t)(e->size ? (k->size1 < k->size0 ? 0 : e->size * k->size1 / (k->size0 ? k->size0 : 1)) : k->size1);
    p->shape = (uint8_t)(e->shape >= 0 ? e->shape : k->shape);
    p->fade = (uint8_t)(e->fade >= 0 ? e->fade : k->fade);
    p->flags = (uint8_t)(k->flags | (e->screen ? FL_SCREEN : 0));
    p->color = (uint8_t)(e->color == 0 ? 0 : 1);
    live++;
}

int tc_fx_emit(const tc_fx_opts *e, int x, int y) {
    const kind *k = find_kind(e->kind);
    if (!k || !lease_pool()) return 0;
    int n = e->n > 0 ? e->n : k->n;
    n = n > tc_fx_particle_cap() ? tc_fx_particle_cap() : n;
    for (int i = 0; i < n; i++)
        spawn(k, e, x, y, e->life ? e->life : fx_ticks(k->lmin + (k->lmax > k->lmin ? fx_rand_range(0, k->lmax - k->lmin) : 0)));
    return n;
}

int tc_fx_particle_xy(int i, int *x, int *y) {
    if (!pool) return 0;
    for (int j = 0; j < hi; j++)
        if (pool[j].life && i-- == 0) { *x = pool[j].x >> 16; *y = pool[j].y >> 16; return 1; }
    return 0;
}

static void weather_spawn(int y, int prefill) {
    const kind *k = &KINDS[weather.kind];
    tc_fx_opts e = { .kind = k->name, .n = 1, .w = tc_width(), .color = -1, .screen = 1, .shape = -1, .fade = -1, .gravity = TC_FX_NOVAL, .friction = TC_FX_NOVAL,
                     .angle = TC_FX_NOANGLE, .spread = TC_FX_NOANGLE };
    int fall = ((tc_height() + 8 - y) << 16) / k->smin + 2;            /* Frames at 30 fps until the slowest particle leaves the screen. */
    e.life = fx_ticks(prefill ? fall : (tc_height() + 8 + 4) * 65536 / k->smin + 2);
    tc_fx_emit(&e, 0, y);
}

void tc_fx_weather(const char *name, int rate_256) {
    int was = weather.kind;
    weather.kind = !name ? -1 : !strcmp(name, "rain") ? K_RAIN : !strcmp(name, "snow") ? K_SNOW : -1;
    weather.rate = weather.kind < 0 ? 0 : rate_256;
    weather.acc = 0;
    if (weather.kind >= 0 && weather.kind != was && lease_pool()) {
        const kind *k = &KINDS[weather.kind];
        int n = weather.rate * (((tc_height() + 8) << 16) / ((k->smin + k->smax) / 2)) / 256;
        for (int i = 0; i < n && i < tc_fx_particle_cap() - live; i++) weather_spawn(fx_rand_range(-4, tc_height()), 1);
    }
}

void fx_particles_update(void) {
    if (weather.kind >= 0 && lease_pool()) {
        weather.acc += weather.rate;
        while (weather.acc >= 256) { weather.acc -= 256; weather_spawn(-4, 0); }
    }
    if (!pool) return;
    int scale = fx_scale();
    tc_chip_acc.pixels += (uint32_t)(live * TC_FX_PARTICLE_COST);
    for (int i = 0; i < hi; i++) {
        particle *p = &pool[i];
        if (!p->life) continue;
        p->vy += p->g;
        p->vx = mul16(p->vx, p->friction);
        p->vy = mul16(p->vy, p->friction);
        p->x += p->vx;
        p->y += p->vy;
        if (p->flags & FL_WOBBLE) { p->phase = (uint16_t)(p->phase + (scale >> 5)); p->x += mul16(fx_sin(p->phase), scale) >> 1; }
        if (--p->life == 0) live--;
    }
    while (hi > 0 && !pool[hi - 1].life) hi--;
}

static void put(const particle *p, int x, int y, int alpha16) {
    if (alpha16 >= 16 || fx_bayer4(x, y) < alpha16) tc_pset(x, y, p->color);
}

static void draw_one(const particle *p) {
    int x = p->x >> 16, y = p->y >> 16;
    int alpha = 16;
    if (p->fade == TC_FX_FADE_DITHER) { alpha = p->life * 32 / p->maxlife; if (alpha > 16) alpha = 16; }
    if (p->fade == TC_FX_FADE_BLINK && p->life * 10 < p->maxlife * 3 && ((p->life * 30 / tc_fps()) & 1)) return;
    int size = p->size1 + ((p->size0 - p->size1) * p->life + p->maxlife / 2) / p->maxlife;
    switch (p->shape) {
    case TC_FX_SHAPE_PIXEL: put(p, x, y, alpha); break;
    case TC_FX_SHAPE_DOT: {
        int flutter = (p->flags & FL_WOBBLE) && ((p->phase >> 12) & 1);
        for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) if (!(flutter && i + j == 1)) put(p, x + i, y + j, alpha);
        break; }
    case TC_FX_SHAPE_RECT:
        for (int j = 0; j < size; j++) for (int i = 0; i < size; i++) put(p, x + i, y + j, alpha);
        break;
    case TC_FX_SHAPE_LINE: {
        int tx = x - (int)(((int64_t)p->vx * size) >> 17), ty = y - (int)(((int64_t)p->vy * size) >> 17);
        tc_color(p->color);
        tc_line(x, y, tx, ty);
        break; }
    default:
        if (alpha >= 16) { tc_color(p->color); if (size <= 0) tc_pset(x, y, p->color); else tc_circfill(x, y, size); break; }
        for (int j = -size; j <= size; j++) for (int i = -size; i <= size; i++) if (i * i + j * j <= size * size + size / 2) put(p, x + i, y + j, alpha);
    }
}

void fx_particles_draw(void) {
    if (!pool) return;
    for (int i = 0; i < hi; i++) {
        const particle *p = &pool[i];
        if (!p->life) continue;
        int cx = tc.cam_x, cy = tc.cam_y;
        if (p->flags & FL_SCREEN) tc.cam_x = tc.cam_y = 0;
        draw_one(p);
        tc.cam_x = cx;
        tc.cam_y = cy;
    }
}

void tc_fx_particles(void) {
    fx_pen pen;
    fx_pen_begin(&pen, 1);
    fx_particles_draw();
    fx_popups_draw();
    fx_pen_end(&pen);
    manual = 1;
}

int fx_particles_manual(void) { int m = manual; manual = 0; return m; }
