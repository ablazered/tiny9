/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The frame loop of the Doom port, one Doom tic per update, shared by the cart and the x86 test reference. */
#include <stddef.h>
#include <string.h>
#include "doom_loop.h"
#include "doom_audio.h"
#include "doom_save.h"
/* The console keyboard is declared here because this file is also built for x86 with its C library. */
#ifdef __wasm__
#define DL_IMPORT(n) __attribute__((import_module("env"), import_name(n)))
#else
#define DL_IMPORT(n)
#endif
DL_IMPORT("kbd_open") int tc_i_kbd_open(const char *prompt, int prompt_len, const char *def, int def_len, int maxlen, int flags);
DL_IMPORT("kbd") int kbd(void *dst, int dst_len);
enum { KBD_UPPER = 2 };
#include "doomgeneric.h"
#include "doomkeys.h"
#include "doomstat.h"
#include "d_loop.h"
#include "s_sound.h"
#include "m_controls.h"
#include "i_video.h"
#include "p_local.h"

void D_DoomMain(void);
boolean D_DoomMainDone(void);
boolean D_Wiping(void);
void D_Display(void);
void I_StartFrame(void);
boolean M_AsksYesNo(void);
boolean M_HasParent(void);
char *M_SaveEntry(void);
void M_SaveEntryDone(boolean keep);
extern int sfxVolume, musicVolume, showMessages, screenblocks, detailLevel, mouseSensitivity;
void S_SetSfxVolume(int v);
void S_SetMusicVolume(int v);
void R_SetViewSize(int blocks, int detail);
extern boolean menuactive;
extern int usegamma;

const char *dl_iwad = "freedoom1.wad";
static uint32_t vclock;
static int created, started, updates, ticks;

void DG_Init(void) {}
void DG_SleepMs(uint32_t ms) { vclock += ms; }
uint32_t DG_GetTicksMs(void) { return vclock; }
void DG_SetWindowTitle(const char *t) { (void)t; }
void DG_DrawFrame(void) {}

static struct { unsigned char pressed, key; } q[64];
static int qh, qt;
static void push(int pressed, unsigned char key) { if (((qt + 1) & 63) != qh) { q[qt].pressed = (unsigned char)pressed; q[qt].key = key; qt = (qt + 1) & 63; } }

int DG_GetKey(int *pressed, unsigned char *key)
{
    if (qh == qt) return 0;
    *pressed = q[qh].pressed; *key = q[qh].key; qh = (qh + 1) & 63;
    return 1;
}

enum { B_LEFT, B_RIGHT, B_UP, B_DOWN, B_A, B_B, B_X, B_Y, B_START, B_SELECT, NBTN };
static unsigned prev;
static unsigned char sent[NBTN];      /* The Doom key that each button pressed, stored so that the release sends the same key. */

static unsigned char key_of(int b, unsigned held)
{
    int yesno = M_AsksYesNo(), menu = menuactive, y = held >> B_Y & 1, x = held >> B_X & 1;
    switch (b) {
    case B_LEFT: return KEY_LEFTARROW;
    case B_RIGHT: return KEY_RIGHTARROW;
    case B_UP: return automapactive && y && !menu ? '=' : KEY_UPARROW;
    case B_DOWN: return automapactive && y && !menu ? '-' : KEY_DOWNARROW;
    case B_A: return yesno ? 'y' : menu ? KEY_ENTER : KEY_FIRE;
    case B_B: return yesno ? 'n' : menu ? (M_HasParent() ? KEY_BACKSPACE : KEY_ESCAPE) : KEY_RSHIFT;
    case B_X: return KEY_RALT;
    case B_Y: return menu ? 0 : KEY_USE;
    case B_START: return yesno ? 0 : menu ? KEY_ENTER : y ? KEY_TAB : KEY_ESCAPE;
    case B_SELECT: return y ? KEY_PAUSE : x ? KEY_F11 : menu ? 0 : ']';
    }
    return 0;
}

static void buttons(unsigned held)
{
    for (int b = 0; b < NBTN; b++) {
        unsigned m = 1u << b;
        if ((held & m) && !(prev & m)) { sent[b] = key_of(b, held); if (sent[b]) push(1, sent[b]); }
        else if (!(held & m) && (prev & m)) { if (sent[b]) push(0, sent[b]); sent[b] = 0; }
    }
    prev = held;
}

static int kbd_state;
static void save_name(void)
{
    char *name = M_SaveEntry();
    if (!name) { kbd_state = 0; return; }
    if (kbd_state == 0) { if (tc_i_kbd_open("Save name", 9, name, (int)strlen(name), 23, KBD_UPPER) == 0) kbd_state = 1; return; }
    char t[24 * 4 + 1];
    int n = kbd(t, sizeof t);
    if (n == -1) return;
    kbd_state = 0;
    if (n == -2) { M_SaveEntryDone(false); return; }
    int k = 0;                            /* Doom's font has only '!' to '_' and the space. Lowercase letters become uppercase and other characters are dropped. */
    for (int i = 0; i < n && k < 23; i++) {
        int c = (unsigned char)t[i];
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c == ' ' || (c >= '!' && c <= '_')) name[k++] = (char)c;
    }
    name[k] = 0;
    M_SaveEntryDone(k > 0);
}

static uint8_t settings_now[8];
static void settings_read(void) { uint8_t s[8] = { (uint8_t)usegamma, (uint8_t)sfxVolume, (uint8_t)musicVolume, (uint8_t)showMessages, (uint8_t)screenblocks, (uint8_t)detailLevel, (uint8_t)mouseSensitivity, 1 }; memcpy(settings_now, s, 8); }
static void settings_load(void)
{
    uint8_t s[8];
    if (doom_settings_get(s, 8) < 0 || s[7] != 1) return;
    usegamma = s[0] < 5 ? s[0] : DL_GAMMA;
    sfxVolume = s[1] < 16 ? s[1] : 8; musicVolume = s[2] < 16 ? s[2] : 8;
    showMessages = s[3] & 1; screenblocks = s[4] >= 3 && s[4] <= 11 ? s[4] : 10; detailLevel = s[5] & 1; mouseSensitivity = s[6] < 10 ? s[6] : 5;
}
static void settings_save(void)
{
    uint8_t old[8]; memcpy(old, settings_now, 8);
    settings_read();
    if (memcmp(old, settings_now, 8)) doom_settings_put(settings_now, 8);
}

static char *args[] = { "doom", "-iwad", NULL, "-kb", NULL, NULL };

static void start_step(void)
{
    static int tables;
    if (!tables) { da_opl_tables(); tables = 1; return; }
    if (!created) {
        static char kb[12];
        int n = DL_ZONE_KB, i = 11;
        kb[i] = 0;
        do { kb[--i] = (char)('0' + n % 10); n /= 10; } while (n);
        args[2] = (char *)dl_iwad; args[4] = kb + i;
        created = 1;
        doomgeneric_Create(5, args);
        usegamma = DL_GAMMA;
        settings_load();                  /* Load the settings before S_Init and R_Init (later steps), which read the volumes and the view size. */
        settings_read();
        key_nextweapon = ']';             /* Next weapon has no key by default (0). SELECT sends this key. */
    } else D_DoomMain();
    started = D_DoomMainDone();
}

void dl_update(unsigned held)
{
    updates++;
    if (!started) { start_step(); return; }
    save_name();
    if (!kbd_state) buttons(held);
    settings_save();
    ticks++;
    vclock = (uint32_t)(((uint64_t)(ticks - 1) * 1000 + DL_FPS - 1) / DL_FPS) + 1;
    I_StartFrame();
    if (D_Wiping()) return;
    TryRunTics();
    S_UpdateSounds(players[consoleplayer].mo);
}

void dl_draw(void)
{
    da_drawing = 1;
    if (started && screenvisible) D_Display();
    da_drawing = 0;
}

int dl_started(void) { return started; }
int dl_updates(void) { return updates; }

/* Test hashes. R_DrawColumn reads past a sprite post, so a few pixels can differ while the game state matches. */
extern byte *I_VideoBuffer;
static uint32_t fnv(uint32_t h, uint32_t v) { for (int i = 0; i < 4; i++) h = (h ^ (v >> 8 * i & 255)) * 16777619u; return h; }
uint32_t dl_picture_hash(void)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < 320 * 200; i++) h = (h ^ I_VideoBuffer[i]) * 16777619u;
    for (int i = 0; i < 256; i++) h = ((h ^ colors[i].r) * 16777619u ^ colors[i].g) * 16777619u, h = (h ^ colors[i].b) * 16777619u;
    return h;
}
uint32_t dl_world_hash(void)          /* Hashes only the mobjs and the player, which a save holds. A load does not restore gametic. */
{
    uint32_t h = 2166136261u;
    if (gamestate != GS_LEVEL) return h;
    for (thinker_t *t = thinkercap.next; t && t != &thinkercap; t = t->next) {
        if (t->function.acp1 != (actionf_p1)P_MobjThinker) continue;
        mobj_t *m = (mobj_t *)t;
        h = fnv(fnv(fnv(fnv(fnv(fnv(h, (uint32_t)m->type), (uint32_t)m->x), (uint32_t)m->y), (uint32_t)m->z), m->angle), (uint32_t)m->health);
        h = fnv(h, (uint32_t)(m->state - states));
    }
    player_t *p = &players[consoleplayer];
    return fnv(fnv(fnv(fnv(h, (uint32_t)p->health), (uint32_t)p->armorpoints), (uint32_t)p->ammo[0]), (uint32_t)p->killcount);
}
uint32_t dl_state_hash(void)
{
    uint32_t h = fnv(2166136261u, (uint32_t)gametic);
    h = fnv(h, (uint32_t)gamestate);
    if (gamestate == GS_LEVEL) {
        for (thinker_t *t = thinkercap.next; t && t != &thinkercap; t = t->next) {
            if (t->function.acp1 != (actionf_p1)P_MobjThinker) continue;
            mobj_t *m = (mobj_t *)t;
            h = fnv(fnv(fnv(fnv(fnv(fnv(h, (uint32_t)m->type), (uint32_t)m->x), (uint32_t)m->y), (uint32_t)m->z), m->angle), (uint32_t)m->health);
            h = fnv(h, (uint32_t)(m->state - states));
        }
        player_t *p = &players[consoleplayer];
        h = fnv(fnv(fnv(fnv(h, (uint32_t)p->health), (uint32_t)p->armorpoints), (uint32_t)p->ammo[0]), (uint32_t)p->killcount);
    }
    return h;
}
