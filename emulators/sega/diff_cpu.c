/* Prints a machine hash every 50 frames under random input. The output must match with and without SEGA_SLOW. Usage: diff_cpu ROM FRAMES */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../common/z80.h"
#include "sega.h"
int main(int argc, char **argv) {
    static uint8_t rom[SG_ROM_MAX + 1024];
    if (argc < 3) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    const uint32_t n = (uint32_t)fread(rom, 1, sizeof rom, f);
    fclose(f);
    const char *e = strrchr(argv[1], '.');
    if (sg_load(rom, n, !strcmp(e, ".gg") ? SG_GG : !strcmp(e, ".sg") ? SG_1000 : SG_SMS, 0)) return 1;
    uint32_t h = 2166136261u, seed = 7;
    for (int k = 0; k < atoi(argv[2]); k++) {
        if (k % 9 == 0) seed = seed * 1103515245u + 12345u;
        sg_frame(k % 9 < 6 ? (int)(seed >> 16 & (k < 1500 ? 0x7F : 0x3F)) : 0, 1);
        const int16_t *s; const int sn = sg_sound(&s);
        for (int i = 0; i < sn; i++) h = (h ^ (uint16_t)s[i]) * 16777619u;
        sg_state_hash(&h);
        const uint32_t regs[] = { cpu.m.w[0], cpu.m.w[1], cpu.m.w[2], cpu.Z_A, cpu.Z_F, cpu.ix, cpu.iy, cpu.sp, cpu.pc, cpu.wz, cpu.r, (uint32_t)cpu.t };
        for (unsigned i = 0; i < sizeof regs / sizeof *regs; i++) h = (h ^ regs[i]) * 16777619u;
        for (int y = 0; y < vdp_height(); y++) for (int x = 0; x < SG_W; x++) h = (h ^ (uint32_t)sg_tone(x, y)) * 16777619u;
        if (k % 50 == 49) printf("%d %08x\n", k, h);
    }
    return 0;
}
