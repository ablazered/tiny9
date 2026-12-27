/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tc.h"
#include "run.h"
#include "script.h"

enum { FPS = 35, RATE = 22050, SAVE_MAX = 65536 };
static FILE *wad;
static long wad_len;
static uint8_t saved[SAVE_MAX];

void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { memcpy(saved, buf, (size_t)(len < SAVE_MAX ? len : SAVE_MAX)); }

int tc_data_read(const char *name, int off, uint8_t *dst, int len)
{
    if (strcmp(name, "Freedoom: Phase 1") || off < 0) return -1;
    if (off >= wad_len || len <= 0) return 0;
    if (len > wad_len - off) len = (int)(wad_len - off);
    fseek(wad, off, SEEK_SET);
    return (int)fread(dst, 1, (size_t)len, wad);
}

static uint8_t *slurp(const char *path, uint32_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "runner: cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)len + 1);
    if (fread(b, 1, (size_t)len, f) != (size_t)len) exit(2);
    fclose(f);
    *n = (uint32_t)len;
    return b;
}

int main(int argc, char **argv)
{
    if (argc < 5) { fprintf(stderr, "usage: runner doom.wasm WAD SCRIPT FRAMES [--shot F,F,... --out PREFIX] [--save FILE] [--wav FILE] [--lag SEED] [--mash N] [--heap KB]\n"); return 2; }
    const char *shots = "", *prefix = "shot", *savefile = NULL, *wavfile = NULL;
    uint32_t lag = 0, heap_kb = 0;
    int mash = 0;
    for (int i = 5; i + 1 < argc; i += 2) {
        if (!strcmp(argv[i], "--shot")) shots = argv[i + 1];
        else if (!strcmp(argv[i], "--out")) prefix = argv[i + 1];
        else if (!strcmp(argv[i], "--save")) savefile = argv[i + 1];
        else if (!strcmp(argv[i], "--wav")) wavfile = argv[i + 1];
        else if (!strcmp(argv[i], "--lag")) lag = (uint32_t)atoi(argv[i + 1]) * 2654435761u | 1;
        else if (!strcmp(argv[i], "--mash")) mash = atoi(argv[i + 1]);
        else if (!strcmp(argv[i], "--heap")) heap_kb = (uint32_t)atoi(argv[i + 1]);
        else { fprintf(stderr, "runner: unknown argument %s\n", argv[i]); return 2; }
    }
    int frames = atoi(argv[4]);
    unsigned *held = script_read(argv[3], frames);
    wad = fopen(argv[2], "rb");
    if (!wad) { fprintf(stderr, "runner: cannot open %s\n", argv[2]); return 2; }
    fseek(wad, 0, SEEK_END); wad_len = ftell(wad);
    static const uint32_t MASK[10] = { TC_BTN_LEFT, TC_BTN_RIGHT, TC_BTN_UP, TC_BTN_DOWN, TC_BTN_A, TC_BTN_B, TC_BTN_X, TC_BTN_Y, TC_BTN_START, TC_BTN_SELECT };
    uint32_t wn;
    uint8_t *bin = slurp(argv[1], &wn);
    if (tc_run_wasm(bin, wn) != 0) { printf("load failed: %s\n", tc_run_error()); return 1; }
    if (heap_kb) tc_wasm_memory_limit(heap_kb * 1024);
    int updates = 0;
    FILE *fw = wavfile ? fopen(wavfile, "wb") : NULL;
    uint32_t total = 0;
    static int16_t pcm[RATE / FPS + 2];
    if (fw) fwrite("RIFF\0\0\0\0WAVEfmt \x10\0\0\0\x01\0\x01\0\x22\x56\0\0\x44\xac\0\0\x02\0\x10\0data\0\0\0\0", 1, 44, fw);
    for (int k = 0; k < frames; k++) {
        if (lag && k) {
            lag ^= lag << 13; lag ^= lag >> 17; lag ^= lag << 5;
            int skip = (int)(lag >> 8 & 7);
            for (int i = 0; i < skip && k + 1 < frames; i++, k++) {
                int m = (int)((uint64_t)(k + 1) * RATE / FPS - (uint64_t)k * RATE / FPS);
                tc_audio_render(pcm, m);
            }
        }
        uint32_t mask = 0;
        for (int b = 0; b < 10; b++) if (held[k] >> b & 1) mask |= MASK[b];
        if (mash) {
            static const uint32_t dir[4] = { TC_BTN_RIGHT, TC_BTN_DOWN, TC_BTN_LEFT, TC_BTN_UP };
            uint32_t f = tc_frame() + (uint32_t)(mash - 1);
            if (f >= 300 && f < 310) mask |= TC_BTN_START;
            else mask |= (f % 12 < 2 ? dir[(f / 48) % 4] : 0) | (f % 20 >= 5 && f % 20 < 7 ? TC_BTN_A : 0);
        }
        tc_set_buttons(mask);
        updates += tc_advance((uint32_t)(((uint64_t)k * 1000 + FPS - 1) / FPS));   /* Rounded up so that exactly one update is due on each call. */
        if (tc_run_error()) break;
        int n = (int)((uint64_t)(k + 1) * RATE / FPS - (uint64_t)k * RATE / FPS);
        tc_audio_render(pcm, n);
        if (fw) fwrite(pcm, 2, (size_t)n, fw);
        total += (uint32_t)n;
        char tag[16], list[1024];
        snprintf(tag, sizeof tag, ",%d,", k + 1); snprintf(list, sizeof list, ",%s,", shots);
        if (strstr(list, tag)) {
            char name[300]; snprintf(name, sizeof name, "%s-%d.bin", prefix, k + 1);
            FILE *f = fopen(name, "wb");
            if (f) { fwrite(tc_screen(), 1, (size_t)tc_phys_bytes(), f); fclose(f); }
        }
    }
    if (fw) { uint32_t v = 36 + 2 * total; fseek(fw, 4, SEEK_SET); fwrite(&v, 4, 1, fw); v = 2 * total; fseek(fw, 40, SEEK_SET); fwrite(&v, 4, 1, fw); fclose(fw); }
    tc_save_flush();
    if (savefile) { FILE *f = fopen(savefile, "wb"); if (f) { fwrite(saved, 1, SAVE_MAX, f); fclose(f); } }
    for (int u = 1; u < SAVE_MAX / 8; u++) {
        uint32_t h[2]; memcpy(h, saved + 8 * u, 8);
        if (h[0] || h[1]) printf("H %d %08x %08x\n", u, h[0], h[1]);
    }
    printf("runner: memory %u KB\n", (unsigned)(tc_wasm_memory_bytes() / 1024));
    printf("runner: frames=%d updates=%d error=%s\n", frames, updates, tc_run_error() ? tc_run_error() : "none");
    return tc_run_error() ? 1 : 0;
}
