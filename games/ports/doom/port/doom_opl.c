/* SPDX-License-Identifier: GPL-2.0-or-later */
/* OPL layer under the Chocolate Doom music driver (i_oplmusic.c, opl.h): registers go to the DOSBox OPL emulator (dbopl.c). Timer callbacks run in sample time, as in opl_sdl.c of Chocolate Doom. */
#include <stdint.h>
#include <string.h>
#include "opl.h"
#include "dbopl.h"
#include "doom_audio.h"

enum { RATE = 22050, MAXCB = 64 };
static Chip chip;
static int ready, paused;
static struct { uint64_t at; opl_callback_t cb; void *data; } cbs[MAXCB];
static int ncb;
static uint64_t now;                         /* samples rendered since OPL_Init */

/* The emulator tables are built in a separate update: one call is too short for both the tables and a step of the Doom start. */
static int tables;
void da_opl_tables(void) { if (!tables) { DBOPL_InitTables(); tables = 1; } }

opl_init_result_t OPL_Init(unsigned int port_base)
{
    (void)port_base;
    da_opl_tables();
    Chip__Chip(&chip);
    Chip__Setup(&chip, RATE);
    ncb = 0; now = 0; paused = 0; ready = 1;
    return OPL_INIT_OPL2;
}
void OPL_Shutdown(void) { ready = 0; }
void OPL_SetSampleRate(unsigned int rate) { (void)rate; }
void OPL_WriteRegister(int reg, int value) { Chip__WriteReg(&chip, (Bit32u)reg, (Bit8u)value); }

void OPL_InitRegisters(int opl3)                 /* From opl.c of Chocolate Doom 3.1.0, OPL2 part. */
{
    (void)opl3;
    for (int r = OPL_REGS_LEVEL; r <= OPL_REGS_LEVEL + OPL_NUM_OPERATORS; ++r) OPL_WriteRegister(r, 0x3f);
    for (int r = OPL_REGS_ATTACK; r <= OPL_REGS_WAVEFORM + OPL_NUM_OPERATORS; ++r) OPL_WriteRegister(r, 0x00);
    for (int r = 1; r < OPL_REGS_LEVEL; ++r) OPL_WriteRegister(r, 0x00);
    OPL_WriteRegister(OPL_REG_TIMER_CTRL, 0x60);
    OPL_WriteRegister(OPL_REG_TIMER_CTRL, 0x80);
    OPL_WriteRegister(OPL_REG_WAVEFORM_ENABLE, 0x20);
    OPL_WriteRegister(OPL_REG_FM_MODE, 0x40);
}

void OPL_SetCallback(uint64_t us, opl_callback_t callback, void *data)
{
    if (ncb == MAXCB) return;
    cbs[ncb].at = now + us * RATE / 1000000u; cbs[ncb].cb = callback; cbs[ncb].data = data; ncb++;
}
void OPL_ClearCallbacks(void) { ncb = 0; }
void OPL_AdjustCallbacks(float factor)
{
    for (int i = 0; i < ncb; i++) cbs[i].at = now + (uint64_t)((float)(cbs[i].at - now) * factor);
}
void OPL_Lock(void) {}
void OPL_Unlock(void) {}
void OPL_SetPaused(int p) { paused = p; }
void OPL_Delay(uint64_t us) { (void)us; }

void da_music_render(int32_t *out, int n)
{
    static int32_t buf[1024];
    if (!ready || paused) return;
    while (n > 0) {
        int k = -1;
        for (int i = 0; i < ncb; i++) if (k < 0 || cbs[i].at < cbs[k].at) k = i;
        if (k >= 0 && cbs[k].at <= now) {
            opl_callback_t cb = cbs[k].cb; void *d = cbs[k].data;
            cbs[k] = cbs[--ncb];
            cb(d);
            continue;
        }
        int m = n > 1024 ? 1024 : n;
        if (k >= 0 && cbs[k].at - now < (uint64_t)m) m = (int)(cbs[k].at - now);
        Chip__GenerateBlock2(&chip, (Bitu)m, buf);
        for (int i = 0; i < m; i++) out[i] += buf[i];
        out += m; n -= m; now += (uint64_t)m;
    }
}
