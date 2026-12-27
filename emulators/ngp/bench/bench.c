/* Benchmark of the TLCS-900/H. The cart runs one machine frame (199 lines of 515 cycles, 6.144 MHz) per update. Full speed is 60 updates/s. */
#include "../tlcs.h"
#include "tc_api.h"

enum { LINES = 199, LINE = 515 };
static uint8_t rom[PAGE + 16], ram[PAGE];
static const uint8_t CODE[] = {
    0x44, 0x00, 0x40, 0x00, 0x00,           /* ld XIX,4000h */
    0x45, 0x00, 0x50, 0x00, 0x00,           /* ld XIY,5000h */
    0x31, 0xFF, 0x00,                       /* ld BC,255 */
    0xD5, 0xF1, 0x20,                       /* L: ld WA,(XIX+) */
    0x9D, 0x04, 0x80,                       /* add WA,(XIY+4) */
    0xBD, 0x04, 0x50,                       /* ld (XIY+4),WA */
    0xD8, 0xEF, 0x03,                       /* srl 3,WA */
    0xD8, 0xCC, 0x3F, 0x00,                 /* and WA,3Fh */
    0x94, 0xF0,                             /* cp WA,(XIX) */
    0x6E, 0x02,                             /* jr NZ,+2 */
    0xDB, 0x61,                             /* inc 1,HL */
    0xD3, 0x07, 0xF4, 0xE0, 0x22,           /* ld DE,(XIY+WA) */
    0xB4, 0xCC,                             /* bit 4,(XIX) */
    0x1E, 0x10, 0x00,                       /* calr S */
    0xF5, 0xF6, 0x62,                       /* ld (XIY+),XDE */
    0xD9, 0x1C, 0xD9,                       /* djnz BC,L */
    0x38, 0x58,                             /* push XWA / pop XWA */
    0xD1, 0x00, 0x68, 0x61,                 /* incw 1,(6800h) */
    0x68, 0xC4,                             /* jr start */
    0x00, 0x00,
    0xD8, 0x8A, 0xEA, 0x13, 0x0E,           /* S: ld DE,WA / exts XDE / ret */
};
uint8_t io_rd(uint32_t a) { (void)a; return 0; }
void io_wr(uint32_t a, uint8_t v) { (void)a; (void)v; }
int io_irq(void) { return 0; }
void io_swi1(void) {}
const uint8_t *io_page(uint32_t page) { return rd_page[page]; }

TC_EXPORT("bench_passes") int bench_passes(void) { return ram[0x2800] | ram[0x2801] << 8; }
TC_EXPORT("init") void init(void) {
    set_fps(60);
    for (unsigned i = 0; i < sizeof CODE; i++) rom[i] = CODE[i];
    for (unsigned i = 0; i < 0x2000; i++) ram[i] = (uint8_t)(i * 167u >> 3);
    tlcs_reset();
    rd_page[0x200000 >> PAGE_BITS] = rom;
    rd_page[1] = wr_page[1] = ram;
    cpu9.pc = 0x200000;
    cpu9.r[XSP] = 0x6C00;
}
static void number(const char *name, unsigned v, int y) {
    char s[48];
    int n = 0, d = 1000000000;
    while (*name) s[n++] = *name++;
    while (d > 1 && v / (unsigned)d == 0) d /= 10;
    for (; d; d /= 10) s[n++] = (char)('0' + v / (unsigned)d % 10);
    s[n] = 0;
    print(s, 8, y);
    if (y == 60) printh(s);
}
static unsigned updates;
TC_EXPORT("update") void update(void) {
    for (int i = 0; i < LINES; i++) { cpu_cycles -= LINE; tlcs_run(); }
    updates++;
}
TC_EXPORT("draw") void draw(void) {
    static unsigned shown;
    if (updates - shown < 300) return;
    shown = updates;
    cls(0); color(7);
    print("TLCS-900/H bench: a frame an update", 8, 8);
    number("passes ", (unsigned)bench_passes(), 30);
    number("BENCH900 updates ", updates, 60);
}
