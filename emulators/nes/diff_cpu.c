/* Usage: diff_cpu ROM FRAMES [DRAW_EVERY]. Prints CPU, RAM, video and sound state per frame to compare NES_CPU_FORCE_SLOW builds. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nes_core.c"
static uint32_t hs;
void nn_sound(const uint8_t *u8, int n) { for (int i = 0; i < n; i++) hs = hs * 16777619u ^ u8[i]; }
void nn_sound_reset(void) { hs = 0; }
static uint32_t h(const uint8_t *b, int n) { uint32_t x = 2166136261u; for (int i = 0; i < n; i++) x = (x ^ b[i]) * 16777619u; return x; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: diff_cpu ROM FRAMES [DRAW_EVERY]\n"); return 2; }
    static uint8_t rom[1 << 20];
    FILE *f = fopen(argv[1], "rb"); if (!f) return 2; uint32_t len = (uint32_t)fread(rom, 1, sizeof rom, f); fclose(f);
    int frames = atoi(argv[2]), draw_every = argc > 3 ? atoi(argv[3]) : 1;
    if (nc_load(rom, len)) { printf("load failed: %s\n", nc_error()); return 1; }
    uint32_t seed = 12345; uint8_t pad = 0;
    for (int i = 0; i < frames; i++) {
        seed = seed * 1103515245u + 12345u;
        if (i % 7 == 0) pad = (uint8_t)(seed >> 16);
        if (i == 30 || i == 31) pad = NC_START;
        nc_frame(pad, draw_every ? i % draw_every == 0 : 0);
        const nes_cpu_t *c = &nes->nes_cpu;
        printf("%d pc=%04x a=%02x x=%02x y=%02x sp=%02x p=%02x cyc=%u ram=%08x pix=%08x snd=%08x ppuc=%02x%02x v=%04x\n", i, c->PC, c->A, c->X, c->Y, c->SP, c->P, c->cycles,
               h(c->cpu_ram, 2048), h(nes->nes_draw_data, 256 * 240), hs, nes->nes_ppu.CTRL_V, nes->nes_ppu.MASK_b, nes->nes_ppu.v_reg);
    }
    return 0;
}
