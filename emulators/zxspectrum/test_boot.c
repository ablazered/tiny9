/* Test: fast boot and real boot leave the same RAM, except FRAMES and the area below the stack. Usage: test_boot ROM.rom (real ROM) */
#include <stdio.h>
#include <string.h>
#include "zx.h"

static uint8_t rom[16384], ram[2][65536];
static uint16_t sp[2];
static void boot(int fast) {
    zx_init(rom, fast);
    for (int i = 0; i < 160; i++) zx_run(58333);
    memcpy(ram[fast], zx.mem, 65536);
    sp[fast] = cpu.sp;
}
int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : 0;
    if (!f || fread(rom, 1, sizeof rom, f) != sizeof rom) { printf("usage: test_boot ROM.rom\n"); return 2; }
    fclose(f);
    boot(0); boot(1);
    int diff = 0, lim = (sp[0] < sp[1] ? sp[0] : sp[1]) - 0x40;
    for (int a = 0x4000; a < lim; a++) if (ram[0][a] != ram[1][a] && (a < 0x5C78 || a > 0x5C7A)) diff++;
    printf("test_boot: %d bytes differ between the real and the fast boot (SP %04X / %04X)\n", diff, sp[0], sp[1]);
    return diff != 0;
}
