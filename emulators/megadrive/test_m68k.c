/* Musashi 68000 instruction tests. RAM at 0 and 0x300000, code at 0x10000, device at 0x100000: +0 fail, +4 pass, +C interrupt level. */
#include <stdio.h>
#include <string.h>
#include "m68k.h"
#include "m68kconf.h"

const uint8_t *m68k_rd[M68K_PAGES];
uint8_t *m68k_wr[M68K_PAGES];
static uint8_t low[0x20000] __attribute__((aligned(4))), high[0x10000] __attribute__((aligned(4)));
static unsigned passed, bad, upper;
unsigned bus_read8(unsigned a) { (void)a; return 0; }
unsigned bus_read16(unsigned a) { (void)a; return 0; }
void bus_write8(unsigned a, unsigned v) { (void)a; (void)v; }
void bus_write16(unsigned a, unsigned v) {
    if (a >> 16 != 0x10) return;
    if (!(a & 2)) { upper = v; return; }
    switch (a & 0xFFFC) { case 0: bad++; break; case 4: passed++; break; case 12: m68k_set_irq(v & 7); m68k_end_timeslice(); break; default: break; }
}
int md_int_ack(int level) { (void)level; return (int)M68K_INT_ACK_AUTOVECTOR; }
int md_illegal(int opcode) { (void)opcode; return 0; }
static void put(uint8_t *m, unsigned a, unsigned v) { m[(a) ^ 1] = (uint8_t)v; }
static void put32(uint8_t *m, unsigned a, unsigned v) { for (int i = 0; i < 4; i++) put(m, a + (unsigned)i, v >> (24 - i * 8)); }
int main(int argc, char **argv) {
    int failed = 0;
    unsigned all = 0;
    m68k_init(); m68k_set_cpu_type(M68K_CPU_TYPE_68000);
    for (unsigned i = 0; i < sizeof low >> M68K_PAGE_BITS; i++) m68k_rd[i] = m68k_wr[i] = low + (i << M68K_PAGE_BITS);
    for (unsigned i = 0; i < sizeof high >> M68K_PAGE_BITS; i++) m68k_rd[(0x300000 >> M68K_PAGE_BITS) + i] = m68k_wr[(0x300000 >> M68K_PAGE_BITS) + i] = high + (i << M68K_PAGE_BITS);
    for (int k = 1; k < argc; k++) {
        FILE *f = fopen(argv[k], "rb");
        if (!f) return 2;
        memset(low, 0, sizeof low); memset(high, 0, sizeof high);
        for (int c, a = 0x10000; (c = fgetc(f)) != EOF; a++) put(low, (unsigned)a, (unsigned)c);
        fclose(f);
        put32(low, 0, 0x3F0); put32(low, 4, 0x10000);
        passed = bad = 0;
        m68k_set_irq(0); m68k_pulse_reset();
        for (int i = 0; i < 40000 && !(passed + bad); i++) m68k_execute(100000);
        all += passed;
        if (bad || !passed) { failed++; printf("FAIL %s: %u passed, %u failed\n", argv[k], passed, bad); }
    }
    printf("test_m68k: %d files, %u checks passed, %d files failed\n", argc - 1, all, failed);
    return failed != 0;
}
