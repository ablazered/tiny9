/* Runs a CP/M .com test on the Z80 core. Usage: test_z80 FILE [expected-T-states] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../common/z80.h"

static uint8_t mem[65536];
uint8_t zx_rd(uint16_t a) { cpu.t += 3; return mem[a]; }
void zx_wr(uint16_t a, uint8_t v) { cpu.t += 3; mem[a] = v; }
uint8_t zx_fetch(uint16_t a) { cpu.t += 4; return mem[a]; }
uint8_t zx_in(uint16_t p) { (void)p; cpu.t += 4; return 0xFF; }
void zx_out(uint16_t p, uint8_t v) { (void)p; (void)v; cpu.t += 4; }

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f) { printf("cannot open %s\n", argv[1]); return 2; }
    size_t n = fread(mem + 0x100, 1, 0xFE00, f);
    fclose(f);
    z80_reset();
    cpu.pc = 0x100;
    mem[0] = 0xC9; mem[5] = 0xC9;       /* RET at the CP/M warm boot and BDOS entry points. Both calls are trapped below. */
    int64_t total = 0;
    long steps = 0;
    char last = 0;
    int errors = 0;
    for (;;) {
        if (cpu.pc == 0) break;
        if (cpu.pc == 5) {
            if (cpu.m.b[0] == 2) { putchar(cpu.m.b[2]); last = (char)cpu.m.b[2]; }
            else if (cpu.m.b[0] == 9) {
                for (uint16_t a = cpu.Z_DE; mem[a] != '$'; a++) putchar(mem[a]);
            }
            uint8_t lo = mem[cpu.sp], hi = mem[cpu.sp + 1];
            cpu.sp += 2; cpu.pc = (uint16_t)(lo | hi << 8);
            continue;
        }
        cpu.t = 0;
        z80_step();
        total += cpu.t; steps++;
    }
    (void)n; (void)last;
    fflush(stdout);
    printf("\n%ld instructions, %lld T-states\n", steps, (long long)total);
    if (argc > 2 && total != atoll(argv[2])) { printf("FAIL: expected %s T-states\n", argv[2]); errors++; }
    return errors;
}
