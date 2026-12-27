/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Save area: "DOOM", u8 version 1, u8 0, u16 settings len, 16B settings, 6 x {u16 off, u16 len (0 = empty), u24 raw len, u8 0}, slots */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "doom_save.h"

#ifdef __wasm__
#define DS_IMPORT(n) __attribute__((import_module("env"), import_name(n)))
#else
#define DS_IMPORT(n)
#endif
DS_IMPORT("save_get") int save_get(int off, void *o, int o_len);
DS_IMPORT("save_put") int save_put(int off, const void *s, int s_len);

enum { AREA = 65536, HEAD = 4 + 4 + 16, NSLOT = 6, REC = 8, IDX = HEAD, DATA = HEAD + REC * NSLOT, WIN = 4096, MINM = 3, MAXM = MINM + 14 + 255 };

static uint8_t *area;
static int loaded;

static void load(void)
{
    if (loaded) return;
    if (!(area = malloc(AREA))) return;
    loaded = 1;
    if (save_get(0, area, AREA) < 0 || memcmp(area, "DOOM", 4) || area[4] != 1) {
        memset(area, 0, AREA);
        memcpy(area, "DOOM", 4); area[4] = 1;
    }
}
static unsigned rd16(int o) { return area[o] | area[o + 1] << 8; }
static void wr16(int o, unsigned v) { area[o] = (uint8_t)v; area[o + 1] = (uint8_t)(v >> 8); }

/* LZ77 with one flag byte per 8 items. Literal: 1 byte. Match: 2 bytes (12-bit distance - 1, 4-bit length - 3, 15 = one more byte). */
static int compress(const uint8_t *in, int n, uint8_t *out, int cap)
{
    int32_t *head = malloc(sizeof(int32_t) * (4096 + WIN)), *prev = head + 4096;
    if (!head) return -1;
    for (int k = 0; k < 4096; k++) head[k] = -1;
    int o = 0, i = 0, flag_at = 0, bit = 8;
    while (i < n) {
        if (bit == 8) { if (o >= cap) { free(head); return -1; } flag_at = o; out[o++] = 0; bit = 0; }
        int best = 0, dist = 0;
        if (i + MINM <= n) {
            unsigned h = (in[i] << 8 ^ in[i + 1] << 4 ^ in[i + 2]) & 4095;
            for (int j = head[h], tries = 0; j >= 0 && i - j <= WIN && tries < 8; j = prev[j % WIN], tries++) {
                int l = 0;
                while (l < MAXM && i + l < n && in[j + l] == in[i + l]) l++;
                if (l > best) { best = l; dist = i - j; if (l == MAXM) break; }
            }
        }
        int step = best >= MINM ? best : 1;
        if (best >= MINM) {
            if (o + 3 > cap) { free(head); return -1; }
            int L = best - MINM;
            out[flag_at] |= (uint8_t)(1 << bit);
            out[o++] = (uint8_t)((dist - 1) >> 4);
            out[o++] = (uint8_t)(((dist - 1) & 15) << 4 | (L < 15 ? L : 15));
            if (L >= 15) out[o++] = (uint8_t)(L - 15);
        } else {
            if (o >= cap) { free(head); return -1; }
            out[o++] = in[i];
        }
        for (int k = i; k < i + step && k + MINM <= n; k++) {
            unsigned h = (in[k] << 8 ^ in[k + 1] << 4 ^ in[k + 2]) & 4095;
            prev[k % WIN] = head[h]; head[h] = k;
        }
        i += step; bit++;
    }
    free(head);
    return o;
}

static int decompress(const uint8_t *in, int n, uint8_t *out, int cap)
{
    int i = 0, o = 0;
    while (i < n) {
        int flags = in[i++];
        for (int b = 0; b < 8 && i < n; b++) {
            if (flags >> b & 1) {
                if (i + 2 > n) return -1;
                int dist = (in[i] << 4 | in[i + 1] >> 4) + 1, L = in[i + 1] & 15;
                i += 2;
                if (L == 15) { if (i >= n) return -1; L += in[i++]; }
                L += MINM;
                if (dist > o) return -1;
                for (int k = 0; k < L; k++, o++) { if (o == cap) return o; out[o] = out[o - dist]; }
            } else {
                if (o == cap) return o;
                out[o++] = in[i++];
            }
        }
    }
    return o;
}

static int slot_len(int s) { return (int)rd16(IDX + REC * s + 2); }
static int slot_raw(int s) { return (int)(area[IDX + REC * s + 4] | area[IDX + REC * s + 5] << 8 | area[IDX + REC * s + 6] << 16); }
static void set_raw(int s, int n) { area[IDX + REC * s + 4] = (uint8_t)n; area[IDX + REC * s + 5] = (uint8_t)(n >> 8); area[IDX + REC * s + 6] = (uint8_t)(n >> 16); }

int doom_save_get(int slot, uint8_t *dst, int cap)
{
    load();
    if (!loaded || slot < 0 || slot >= NSLOT || !slot_len(slot)) return -1;
    return decompress(area + rd16(IDX + REC * slot), slot_len(slot), dst, cap);
}

static int pack(int skip)
{
    if (skip >= 0) { wr16(IDX + REC * skip, 0); wr16(IDX + REC * skip + 2, 0); set_raw(skip, 0); }
    int o = DATA;
    for (;;) {
        int s = -1;
        for (int k = 0; k < NSLOT; k++)
            if (slot_len(k) && (int)rd16(IDX + REC * k) >= o && (s < 0 || rd16(IDX + REC * k) < rd16(IDX + REC * s))) s = k;
        if (s < 0) break;
        int l = slot_len(s);
        memmove(area + o, area + rd16(IDX + REC * s), (size_t)l);
        wr16(IDX + REC * s, (unsigned)o); o += l;
    }
    return o;
}

int doom_save_put(int slot, const uint8_t *src, int n)
{
    load();
    if (!loaded || slot < 0 || slot >= NSLOT) return -1;
    int old_len = slot_len(slot), old_raw = slot_raw(slot);
    uint8_t *old = old_len ? malloc((size_t)old_len) : NULL;
    if (old_len && !old) return -1;
    if (old) memcpy(old, area + rd16(IDX + REC * slot), (size_t)old_len);
    int o = pack(slot);
    int c = compress(src, n, area + o, AREA - o);
    if (c < 0) {
        if (old) { memcpy(area + o, old, (size_t)old_len); wr16(IDX + REC * slot, (unsigned)o); wr16(IDX + REC * slot + 2, (unsigned)old_len); set_raw(slot, old_raw); }
        free(old);
        return -1;
    }
    free(old);
    wr16(IDX + REC * slot, (unsigned)o); wr16(IDX + REC * slot + 2, (unsigned)c); set_raw(slot, n);
    return save_put(0, area, o + c) < 0 ? -1 : 0;
}

int doom_save_size(int slot) { load(); return loaded && slot >= 0 && slot < NSLOT && slot_len(slot) ? slot_raw(slot) : -1; }

int doom_save_used(void)
{
    load();
    if (!loaded) return 0;
    int used = DATA;
    for (int s = 0; s < NSLOT; s++) used += slot_len(s);
    return used;
}

int doom_settings_get(uint8_t *dst, int n)
{
    load();
    if (!loaded) return -1;
    if (rd16(6) != (unsigned)n) return -1;
    memcpy(dst, area + 8, (size_t)n);
    return 0;
}
void doom_settings_put(const uint8_t *src, int n)
{
    load();
    if (!loaded || n > 16) return;
    if (rd16(6) == (unsigned)n && !memcmp(area + 8, src, (size_t)n)) return;
    wr16(6, (unsigned)n); memcpy(area + 8, src, (size_t)n);
    save_put(0, area, HEAD);
}
