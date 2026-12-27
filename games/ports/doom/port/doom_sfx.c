/* SPDX-License-Identifier: GPL-2.0-or-later */
/* This sound module follows i_sdlsound.c of doomgeneric (Chocolate Doom), including the volume and separation formula of I_SDL_UpdateSoundParams and the level of the music under the effects in Chocolate Doom's SDL mixer. */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
/* The PCM ring of the engine (tc_api.h) is declared here because this file is also built for x86. */
#ifdef __wasm__
#define SFX_IMPORT(n) __attribute__((import_module("env"), import_name(n)))
#else
#define SFX_IMPORT(n)
#endif
SFX_IMPORT("pcm_push") int pcm_push(const void *samples, int samples_len);
SFX_IMPORT("pcm_free") int pcm_free(void);
enum { PCM_RING = 1024 };
#include "doom_audio.h"
#include "doomtype.h"
#include "i_sound.h"
#include "w_wad.h"
#include "z_zone.h"
#include "m_misc.h"
#include "deh_str.h"

enum { NCH = 8, RATE = 22050, FILL = 880, GAIN = 2 };
static struct {
    sfxinfo_t *sfx;
    uint8_t *data;            /* copy of the samples after the 16 skipped ones, shared by the channels that play this lump */
    uint32_t len;
    uint32_t pos, step;       /* 16.16 position and step in the lump's samples */
    int vol;
    int lumpnum;
    unsigned rate;
} ch[NCH];
static boolean use_prefix, initialized;

static snddevice_t devices[] = { SNDDEVICE_SB, SNDDEVICE_PAS, SNDDEVICE_GUS, SNDDEVICE_WAVEBLASTER, SNDDEVICE_SOUNDCANVAS, SNDDEVICE_AWE32 };

static boolean Init(boolean use_sfx_prefix) { use_prefix = use_sfx_prefix; initialized = true; memset(ch, 0, sizeof ch); return true; }
static void Shutdown(void) { initialized = false; }

static int GetSfxLumpNum(sfxinfo_t *sfx)
{
    char name[9];
    if (sfx->link) sfx = sfx->link;
    if (use_prefix) M_snprintf(name, sizeof name, "ds%s", DEH_String(sfx->name));
    else M_StringCopy(name, DEH_String(sfx->name), sizeof name);
    return W_GetNumForName(name);
}

static void release(int c)
{
    if (!ch[c].sfx) return;
    ch[c].sfx = NULL;
    for (int k = 0; k < NCH; k++) if (ch[k].sfx && ch[k].data == ch[c].data) return;
    free(ch[c].data);
}

static void UpdateSoundParams(int c, int vol, int sep)
{
    if (!initialized || c < 0 || c >= NCH) return;
    int left = (254 - sep) * vol / 127, right = sep * vol / 127;
    left = left < 0 ? 0 : left > 255 ? 255 : left;
    right = right < 0 ? 0 : right > 255 ? 255 : right;
    ch[c].vol = (left + right) / 2;
}

static int StartSound(sfxinfo_t *sfx, int c, int vol, int sep)
{
    if (!initialized || c < 0 || c >= NCH) return -1;
    release(c);
    int lump = sfx->lumpnum;
    uint8_t *copy = NULL;
    unsigned rate = 0, len = 0;
    for (int k = 0; k < NCH; k++)
        if (ch[k].sfx && ch[k].lumpnum == lump) { copy = ch[k].data; rate = ch[k].rate; len = ch[k].len; }
    if (!copy) {
        const uint8_t *d = W_CacheLumpNum(lump, PU_CACHE);
        unsigned int lumplen = W_LumpLength(lump);
        /* The reading of the DMX lump follows CacheSFX of i_sdlsound.c (doomgeneric, Chocolate Doom). */
        if (lumplen < 8 || d[0] != 3 || d[1] != 0) return -1;
        rate = d[2] | d[3] << 8; len = d[4] | d[5] << 8 | d[6] << 16 | (unsigned)d[7] << 24;
        if (len > lumplen - 8 || len <= 48 || rate == 0) return -1;
        len -= 32;
        if (!(copy = malloc(len))) return -1;
        memcpy(copy, d + 8 + 16, len);
    }
    ch[c].sfx = sfx; ch[c].lumpnum = lump; ch[c].rate = rate;
    ch[c].data = copy; ch[c].len = len; ch[c].pos = 0;
    ch[c].step = (uint32_t)(((uint64_t)rate << 16) / RATE);
    UpdateSoundParams(c, vol, sep);
    return c;
}

static void StopSound(int c) { if (initialized && c >= 0 && c < NCH) release(c); }
static boolean SoundIsPlaying(int c) { return initialized && c >= 0 && c < NCH && ch[c].sfx != NULL; }

static void mix(int16_t *out, int n)
{
    static int32_t mus[PCM_RING];
    memset(mus, 0, sizeof(int32_t) * (size_t)n);
    da_music_render(mus, n);
    for (int i = 0; i < n; i++) {
        int32_t s = 0;
        for (int c = 0; c < NCH; c++) {
            if (!ch[c].sfx) continue;
            uint32_t k = ch[c].pos >> 16;
            if (k >= ch[c].len) { release(c); continue; }
            s += ((int)ch[c].data[k] - 128) * ch[c].vol;
            ch[c].pos += ch[c].step;
        }
        s = s * GAIN / 2 + mus[i];                                 /* One channel at volume 127 peaks near 16000. */
        out[i] = (int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s);
    }
}

enum { DRY = 440 };                /* The length of the silence in an underrun is unknown. 20 ms is assumed. */
static uint32_t pushed, dry;
void da_sfx_update(void)
{
    static int16_t buf[PCM_RING];
    int queued = PCM_RING - pcm_free(), want = FILL - queued;
    if (pushed && queued == 0) dry += DRY;
    if (want <= 0) return;
    if (want > PCM_RING) want = PCM_RING;
    mix(buf, want);
    pushed += (uint32_t)pcm_push(buf, 2 * want);
}

uint32_t da_played(void) { return pushed + dry - (uint32_t)(PCM_RING - pcm_free()); }

void DG_PumpSound(void) { if (initialized && da_drawing) da_sfx_update(); }  /* patches/0010 adds calls between the parts of a picture and after the lumps of the picture. */
int da_drawing;

static void Update(void) {}
static void CacheSounds(sfxinfo_t *sounds, int n) { (void)sounds; (void)n; }

sound_module_t DG_sound_module = {
    devices, sizeof devices / sizeof devices[0],
    Init, Shutdown, GetSfxLumpNum, Update, UpdateSoundParams, StartSound, StopSound, SoundIsPlaying, CacheSounds,
};

/* i_sound.c binds these libsamplerate settings of the SDL module. The cart does not use them. */
int use_libsamplerate = 0;
float libsamplerate_scale = 0.65f;

