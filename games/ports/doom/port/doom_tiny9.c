/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#define exit tc_exit   /* tc_api.h declares the engine import exit(void), which conflicts with exit(int) of the C library. */
#include "tc_api.h"
#undef exit
#include "doom_loop.h"
#include "doom_audio.h"
#include "doomgeneric.h"
#include "i_video.h"
#ifdef DOOM_BENCH
#include "doomstat.h"
#endif

extern const char *doom_wad_cart;
extern long doom_wad_len;
extern byte *I_VideoBuffer;
extern int doom_quit;

static long wad_len_of(const char *name)
{
    uint8_t h[12];
    if (data_read(name, 0, h, 12) != 12 || h[1] != 'W' || h[2] != 'A' || h[3] != 'D') return -1;
    long n = h[4] | h[5] << 8 | h[6] << 16 | (long)h[7] << 24, off = h[8] | h[9] << 8 | h[10] << 16 | (long)h[11] << 24;
    return off + 16 * n;
}

TC_EXPORT("init") void init(void)
{
    set_fps(DL_FPS);
}

/* Before a hibernation snapshot, free data that can be reread from the WAD. Zeroed free memory makes the snapshot smaller. */
void Z_DropCache(void);
void libc_zero_free(void);
TC_EXPORT("sleep") void sleep(void)
{
    if (!dl_started()) return;
    Z_DropCache();
    libc_zero_free();
}

TC_EXPORT("cart_start") int cart_start(int len)
{
    doom_wad_cart = ""; doom_wad_len = len;
    return 0;
}

#ifdef DOOM_BENCH
/* DOOM_BENCH 1 reads buttons from tests/play.keys (title, menu, E1M1). DOOM_BENCH 2 presses no buttons (title loop with DEMO1). */
#include "bench_keys.inc"
static int bench_draws;
static unsigned bench_held(void)
{
    int u = dl_updates() + 1;
    unsigned m = 0;
    if (DOOM_BENCH == 2 || (DOOM_BENCH == 3 && u > 350)) return 0;
    for (unsigned i = 0; i < sizeof BENCH_KEYS / sizeof BENCH_KEYS[0]; i++)
        if (u >= BENCH_KEYS[i][0] && u <= BENCH_KEYS[i][1]) m |= (unsigned)BENCH_KEYS[i][2];
    return m;
}
static void bench_log(void)
{
    extern int gametic;
    char b[96], *p = b;
    int v[3] = { dl_updates(), bench_draws, gametic };
    const char *lab[3] = { "BENCH updates ", " pictures ", " tic " };
    for (int k = 0; k < 3; k++) {
        for (const char *q = lab[k]; *q; q++) *p++ = *q;
        char t[12]; int n = 0, x = v[k];
        do { t[n++] = (char)('0' + x % 10); x /= 10; } while (x);
        while (n) *p++ = t[--n];
    }
    *p = 0;
    printh(b);
}
#endif

#ifdef DOOM_BENCH
enum { PHASE = 210, PH_FIRST = 350, PH_MUS = 1, PH_MUS2 = 2, PH_VIEW = 4, PH_LOW = 8, PH_BLIT = 16, PH_STOP = 32 };
static const struct { const char *name; int work; } PHASES[] = {
    { "PHASE 0 4 music", PH_MUS }, { "PHASE 1 8 music", PH_MUS | PH_MUS2 }, { "PHASE 2 4 music, view", PH_MUS | PH_VIEW }, { "PHASE 3 4 music, 4 blit", PH_MUS | PH_BLIT },
    { "PHASE 4 4 music, view low detail", PH_MUS | PH_VIEW | PH_LOW }, { "PHASE 5 4 music, no tics", PH_MUS | PH_STOP }, { "PHASE 6 end", 0 },
};
static int phase = -1;
static uint32_t pal[256];
static void picture_out(void);
static void bench_phase(void)
{
    void R_SetViewSize(int blocks, int detail);
    extern int screenblocks;
    int u = dl_updates() - PH_FIRST, n = (int)(sizeof PHASES / sizeof PHASES[0]);
    if (DOOM_BENCH != 3 || u < 0) return;
    if (u % PHASE == 0 && u / PHASE < n) {
        phase = u / PHASE;
        printh(PHASES[phase].name);
        players[consoleplayer].cheats |= CF_GODMODE;
        R_SetViewSize(screenblocks, PHASES[phase].work & PH_LOW ? 1 : 0);
    }
    int w = PHASES[phase].work;
    static int32_t twice[630];
    for (int k = 0; k < (w & PH_MUS2 ? 8 : w & PH_MUS ? 4 : 0); k++) da_music_render(twice, 630);
    if (w & PH_VIEW) dl_draw();
    for (int k = 0; k < (w & PH_BLIT ? 4 : 0); k++) picture_out();
}
#endif

TC_EXPORT("update") void update(void)
{
    if (doom_quit) return;
    if (doom_wad_len < 0) { doom_wad_cart = "Freedoom: Phase 1"; doom_wad_len = wad_len_of(doom_wad_cart); }
    if (doom_wad_len < 0) return;
    unsigned held = 0;
    for (int b = 0; b < 10; b++) if (btn(b)) held |= 1u << b;
#ifdef DOOM_BENCH
    held = bench_held();
    bench_phase();
    if (dl_updates() % 350 == 349) bench_log();
#endif
#ifdef DOOM_SLEEP_TEST
    static uint32_t z[2];
    if (dl_updates() >= 298 && dl_updates() <= 300) {
        uint32_t pages = (uint32_t)__builtin_wasm_memory_size(0) * 16u;
        int k = dl_updates() == 298 ? 0 : 1;
        if (dl_updates() == 299) { sleep(); goto slept; }
        for (uint32_t p = 0; p < pages; p++) { const uint32_t *q = (const uint32_t *)(uintptr_t)(p * 4096u); uint32_t or = 0; for (int i = 0; i < 1024; i += 8) or |= q[i] | q[i + 1] | q[i + 2] | q[i + 3] | q[i + 4] | q[i + 5] | q[i + 6] | q[i + 7]; z[k] += !or; }
        if (k == 0) goto slept;
        char b[80] = "SLEEP zero pages ", *o = b + 17, t2[12]; int n = 0;
        uint32_t v3[3] = { z[0], z[1], pages };
        const char *sep[3] = { " before, ", " after, of ", "" };
        for (int k = 0; k < 3; k++) { uint32_t v = v3[k]; do { t2[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) *o++ = t2[--n]; for (const char *s2 = sep[k]; *s2; s2++) *o++ = *s2; }
        *o = 0; printh(b);
    }
slept:
#endif
#ifdef DOOM_BENCH
    paused = phase >= 0 && PHASES[phase].work & PH_STOP;
#endif
    dl_update(held);
    if (dl_started()) da_sfx_update();
#ifdef DOOM_SAVE_TEST
    {
        void G_SaveGame(int slot, char *description);
        void G_LoadGame(char *name);
        char *P_SaveGameFile(int slot);
        int doom_save_used(void);
        int doom_save_get(int slot, uint8_t *dst, int cap);
        extern uint32_t doom_save_hash; extern long doom_save_len;
        if (dl_updates() == 400) G_SaveGame(0, "TEST");
        if (dl_updates() == 420) {
            int doom_save_size(int slot);
            int sz = doom_save_size(0);
            uint8_t *a = sz > 0 ? malloc((size_t)sz) : NULL;
            int na = a ? doom_save_get(0, a, sz) : -1, v = doom_save_used(), n = 0;
            uint32_t h = 2166136261u;
            for (int i = 0; i < na; i++) h = (h ^ a[i]) * 16777619u;
            free(a);
            char m[80] = "SAVETEST ", *p = m + 9, t[12];
            for (const char *q = na == doom_save_len && h == doom_save_hash ? "same bytes " : "differs bytes "; *q; q++) *p++ = *q;
            for (int k = 0; k < 2; k++) {
                int x = k ? v : na; n = 0;
                if (k) for (const char *q = " used "; *q; q++) *p++ = *q;
                do { t[n++] = (char)('0' + x % 10); x /= 10; } while (x);
                while (n) *p++ = t[--n];
            }
            *p = 0; printh(m);
        }
        if (dl_updates() == 450) G_LoadGame(P_SaveGameFile(0));
    }
#endif
}

static uint32_t pal[256];
static void picture_out(void)
{
    cls(7);
    for (int i = 0; i < 256; i++) pal[i] = (uint32_t)colors[i].r << 16 | (uint32_t)colors[i].g << 8 | colors[i].b;
    blit_pal(I_VideoBuffer, 320 * 200, 320, 200, 320, (width() - 320) / 2, (height() - 200) / 2, pal, sizeof pal, PAL_BPP8 | BLIT_OPAQUE | PAL_PREFER_ATKINSON);
}

#ifdef DOOM_FRAME_HASH
static void frame_hash(void)
{
#ifdef DOOM_FRAME_DUMP
    if (dl_updates() == DOOM_FRAME_DUMP) save_put(0, I_VideoBuffer, 320 * 200);
#else
    uint32_t h[2] = { dl_picture_hash(), dl_state_hash() };
    if (dl_updates() < 8192) save_put(8 * dl_updates(), h, 8);
#endif
}
#endif

/* Frame skip for slow boards: draw if the lag behind the sound clock is under one update, and at least every EVERY_MAX-th time. */
enum { EVERY_MAX = 5, UPDATE_SAMPLES = 630 };
static int picture_due(void)
{
    static int since, last = 1;
    static int32_t least;
    int l = late(), in_time = l == 1 && last == 1;
    int32_t behind = (int32_t)(da_played() - (uint32_t)dl_updates() * UPDATE_SAMPLES);
    last = l;
    since += l;
    least += l;
    if (in_time || behind < least) least = behind;
    if (!in_time && behind - least >= UPDATE_SAMPLES && since < EVERY_MAX) return 0;
    since = 0;
    return 1;
}

TC_EXPORT("draw") void draw(void)
{
    if (doom_quit) return;
#ifdef DOOM_BENCH
    if (phase >= 0) return;
#endif
    if (dl_started() && !picture_due()) return;
    if (!dl_started()) { cls(0); print(doom_wad_len < 0 ? "No levels: add Freedoom: Phase 1" : "Starting", 8, 8); return; }
    static int margin;
    if (!margin) { margin = 1; screen(width(), height(), 7); }
    dl_draw();
#ifdef DOOM_BENCH
    bench_draws++;
#endif
#ifdef DOOM_FRAME_HASH
    frame_hash();
#endif
    da_sfx_update();
    picture_out();
}
