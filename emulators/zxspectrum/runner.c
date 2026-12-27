/* Usage: runner --rom ROM [--tap F|--sna F|--z80 F] [--frames N] [--press FRAME:LEN:BUTTON,...] [--dump N[,N...] PREFIX] (BUTTON is 0..8) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "zx_prog.h"
#include "zx_keys.h"

static uint8_t *slurp(const char *path, long *n) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)*n + 1);
    if (fread(b, 1, (size_t)*n, f) != (size_t)*n) exit(2);
    fclose(f);
    return b;
}
static void dump(const char *prefix, int frame) {
    char name[256];
    snprintf(name, sizeof name, "%s-%d.bin", prefix, frame);
    FILE *f = fopen(name, "wb");
    if (!f) return;
    zx_render(0);
    for (unsigned i = 0; i < sizeof zx_fb; i += 4) {
        unsigned bits = 0;
        for (int p = 0; p < 8; p++) bits = bits << 1 | (zx_fb[i + p / 2] >> (p & 1 ? 3 : 7) & 1);
        fputc((int)bits, f);
    }
    fclose(f);
}
int main(int argc, char **argv) {
    const char *rom = 0, *file = 0, *prefix = "zx";
    int kind = 0, frames = 100, dumps[64], nd = 0, keys[64][3], nk = 0, osk = 0, auto_load = 1;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--rom") && i + 1 < argc) rom = argv[++i];
        else if (!strcmp(argv[i], "--tap") && i + 1 < argc) { file = argv[++i]; kind = ZP_TAP; }
        else if (!strcmp(argv[i], "--sna") && i + 1 < argc) { file = argv[++i]; kind = ZP_SNA; }
        else if (!strcmp(argv[i], "--z80") && i + 1 < argc) { file = argv[++i]; kind = ZP_Z80; }
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--noload")) auto_load = 0;
        else if (!strcmp(argv[i], "--osk")) osk = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--dump") && i + 2 < argc) {
            for (char *s = strtok(argv[++i], ","); s && nd < 64; s = strtok(0, ",")) dumps[nd++] = atoi(s);
            prefix = argv[++i];
        } else if (!strcmp(argv[i], "--press") && i + 1 < argc) {
            for (char *s = strtok(argv[++i], ","); s && nk < 64; s = strtok(0, ",")) { sscanf(s, "%d:%d:%d", &keys[nk][0], &keys[nk][1], &keys[nk][2]); nk++; }
        }
    }
    if (!rom) { fprintf(stderr, "usage: runner --rom ROM [--tap|--sna|--z80 FILE] ...\n"); return 2; }
    long rn, fn = 0;
    uint8_t *r = slurp(rom, &rn), *f = file ? slurp(file, &fn) : 0;
    zp_set_rom(r, "", 0);
    uint8_t *b = zp_buffer((int)(ZP_HDR + fn));
    if (!b) { fprintf(stderr, "file too large\n"); return 2; }
    memset(b, 0, ZP_HDR);
    b[0] = 2; b[1] = (uint8_t)kind; b[2] = (uint8_t)(auto_load ? 1 : 0);
    static const uint8_t KEYMAP[9] = { 26, 25, 10, 5, 35, 1, 15, 16, 30 };   /* Key codes for O, P, Q, A, SPACE, Z, 1, 2 and ENTER, matching games.json. */
    memcpy(b + 4, KEYMAP, 9);
    if (f) memcpy(b + ZP_HDR, f, (size_t)fn);
    if (rn != ZX_ROM_SIZE) { fprintf(stderr, "the ROM must be %d bytes\n", ZX_ROM_SIZE); return 2; }
    if (zp_start((int)(ZP_HDR + fn))) { fprintf(stderr, "start failed: %s\n", zp_error()); return 1; }
    uint8_t btn[9], nav[5];
    for (int fr = 1; fr <= frames; fr++) {
        memset(btn, 0, sizeof btn); memset(nav, 0, sizeof nav);
        for (int k = 0; k < nk; k++) if (fr >= keys[k][0] && fr < keys[k][0] + keys[k][1]) {
            btn[keys[k][2]] = 1;
            if (fr == keys[k][0] && keys[k][2] < 5) nav[keys[k][2]] = 1;
        }
        zp_update(btn, nav, osk && fr == osk);
        for (int d = 0; d < nd; d++) if (dumps[d] == fr) dump(prefix, fr);
    }
    zx_render(0);
    unsigned h = 2166136261u;
    for (unsigned i = 0; i < sizeof zx_fb; i++) h = (h ^ zx_fb[i]) * 16777619u;
    printf("frames=%d pc=%04X sp=%04X border=%d tape_blocks_left=%d screen_hash=%08x\n", frames, cpu.pc, cpu.sp, zx.border, zx_tape_left(), h);
    return 0;
}
