/* NES machine on PeakRacing/nes (Apache-2.0, fetched at build, patched: core.json, nothing of it is in this repository). nes_malloc is a bump arena that is emptied at every load. */
#include <string.h>
#include "nes.h"
#include "nes_core.h"

enum { ARENA = 192 * 1024 };
static uint8_t arena[ARENA] __attribute__((aligned(8)));
static int arena_used, battery, dirty;
static nes_t *nes;
static const char *err;

void *nes_malloc(int n) { n = (n + 7) & ~7; if (n < 0 || arena_used + n > ARENA) return 0; void *p = arena + arena_used; arena_used += n; return p; }
void nes_free(void *p) { (void)p; }
void *nes_memcpy(void *a, const void *b, size_t n) { return memcpy(a, b, n); }
void *nes_memset(void *a, int c, size_t n) { return memset(a, c, n); }
int nes_memcmp(const void *a, const void *b, size_t n) { return memcmp(a, b, n); }
FILE *nes_fopen(const char *f, const char *m) { (void)f; (void)m; return 0; }
size_t nes_fread(void *p, size_t s, size_t n, FILE *f) { (void)p; (void)s; (void)n; (void)f; return 0; }
size_t nes_fwrite(const void *p, size_t s, size_t n, FILE *f) { (void)p; (void)s; (void)n; (void)f; return 0; }
int nes_fseek(FILE *f, long o, int w) { (void)f; (void)o; (void)w; return -1; }
int nes_fclose(FILE *f) { (void)f; return 0; }
long nes_ftell(FILE *f) { (void)f; return 0; }
int nes_remove(const char *f) { (void)f; return -1; }
int nes_draw(int x1, int y1, int x2, int y2, nes_color_t *d) { (void)x1; (void)y1; (void)x2; (void)y2; (void)d; return 0; }
int nes_initex(nes_t *n) { (void)n; return 0; }
int nes_deinitex(nes_t *n) { (void)n; return 0; }
void nes_frame(nes_t *n) { (void)n; }
int nes_sound_output(uint8_t *b, size_t len) { nn_sound(b, (int)len); return 0; }

const char *nc_error(void) { return err; }
static int pal_header(const uint8_t *h) {                          /* In NES 2.0 byte 12, the value 1 is PAL and 3 is Dendy. Both run at 50 Hz. */
    return (h[7] >> 2 & 3) == 2 ? (h[12] & 3) == 1 || (h[12] & 3) == 3 : (h[9] & 1) != 0;
}
int nc_load(const uint8_t *rom, uint32_t len) {
    err = 0; nes = 0; battery = dirty = 0; arena_used = 0;
    if (len < NC_HEADER || memcmp(rom, "NES\x1a", 4)) { err = "not an NES ROM (no iNES header)"; return -1; }
    nes = nes_init();
    if (!nes) { err = "no memory for the machine"; return -1; }
    const uint32_t trainer = rom[6] & 4 ? 512 : 0;
    const uint32_t prg = (rom[7] >> 2 & 3) == 2 ? ((uint32_t)(rom[9] & 15) << 8 | rom[4]) : rom[4];
    if (len < NC_HEADER + trainer + prg * 16384u) { err = "the ROM file is shorter than its header says"; nes = 0; return -1; }
    if (nes_load_rom(nes, rom) != NES_OK) { err = "a board (mapper) this machine does not run"; nes = 0; return -1; }
    if (pal_header(rom)) nes_timing_set_pal(nes);
    nes_run_start(nes);
    battery = (rom[6] & 2) && nes->nes_rom.sram;
    nes->nes_rom.sram_dirty = 0;
    return 0;
}
void nc_frame(uint8_t pad, int draw) {
    nes_joypad_t *j = &nes->nes_cpu.joypad;
    j->R1 = !!(pad & NC_RIGHT); j->L1 = !!(pad & NC_LEFT); j->U1 = !!(pad & NC_UP); j->D1 = !!(pad & NC_DOWN);
    j->A1 = !!(pad & NC_A); j->B1 = !!(pad & NC_B); j->SE1 = !!(pad & NC_SELECT); j->ST1 = !!(pad & NC_START);
    nes->nes_frame_skip_count = draw ? 0 : 1;           /* With NES_FRAME_SKIP 1, a frame that is not drawn also runs the CPU, the sprite 0 test and the sound. */
    nes_run_frame(nes);
    if (nes->nes_rom.sram_dirty) { dirty = 1; nes->nes_rom.sram_dirty = 0; }
}
const uint8_t *nc_pixels(void) { return nes->nes_draw_data; }
int nc_backdrop(void) { return nes->nes_ppu.palette_indexes[0] & 63; }
int nc_fps(void) { return nes->timing.frame_rate; }
int nc_mapper(void) { return nes->nes_rom.mapper_number; }
uint8_t *nc_sram(uint32_t *size) { *size = battery ? NC_SRAM : 0; return battery ? nes->nes_rom.sram : 0; }
int nc_dirty(void) { int d = dirty; dirty = 0; return d; }
const uint8_t *nc_ram(void) { return nes->nes_cpu.cpu_ram; }
uint32_t nc_id(void) { return nes->nes_rom.rom_crc; }
