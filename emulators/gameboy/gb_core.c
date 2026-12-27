/* Game Boy machine on Peanut-GB (MIT, fetched at build time, see core.json). The Peanut-GB divider runs fast during HALT, so extra steps are not run. */
#include <string.h>
#include "gb_apu.h"
#include "gb_core.h"

struct gb_s;
static uint8_t audio_rd(struct gb_s *g, uint16_t addr);
static void audio_wr(struct gb_s *g, uint16_t addr, uint8_t v);
#define audio_read(addr) audio_rd(gb, addr)
#define audio_write(addr, val) audio_wr(gb, addr, val)
#define ENABLE_SOUND 1
#define ENABLE_LCD 1
#include "peanut_gb.h"

enum { CRAM_MAX = 32768, SERIAL_MAX = 256, FRAME_T = 70224, STEPS_PER_CHUNK = 128 };
static struct gb_s gb;
static const uint8_t *rom;
static uint8_t cram[CRAM_MAX], serial_out[SERIAL_MAX];
static uint32_t cram_size;
static int steps_due, steps_done;
static int serial_n, cram_dirty, has_rtc, started;

static uint32_t counter(void) { return (uint32_t)gb.hram_io[IO_DIV] << 8 | (gb.counter.div_count & 0xFFu); }
static void sync(void) { steps_done += gb_apu_sync(counter(), steps_due - steps_done); }
static uint8_t audio_rd(struct gb_s *g, uint16_t addr) { (void)g; if (started) sync(); return gb_apu_rd((uint8_t)(addr - 0xFF00)); }
static void audio_wr(struct gb_s *g, uint16_t addr, uint8_t v) { (void)g; if (started) sync(); gb_apu_wr((uint8_t)(addr - 0xFF00), v); }

static uint8_t rom_read(struct gb_s *g, const uint_fast32_t a) { (void)g; return rom[a]; }
static uint8_t cram_read(struct gb_s *g, const uint_fast32_t a) { (void)g; return a < CRAM_MAX ? cram[a] : 0xFF; }
static void cram_write(struct gb_s *g, const uint_fast32_t a, const uint8_t v) { (void)g; if (a < CRAM_MAX) { cram[a] = v; cram_dirty = 1; } }
static void failed(struct gb_s *g, const enum gb_error_e e, const uint16_t a) { (void)g; (void)e; (void)a; }
static void serial_tx(struct gb_s *g, const uint8_t b) { (void)g; if (serial_n < SERIAL_MAX) serial_out[serial_n++] = b; }
static void line(struct gb_s *g, const uint8_t *pixels, const uint_fast8_t y) { (void)g; gb_line(y, pixels); }   /* Bits 0..1 of each pixel are the shade. gb_line ignores the palette bits above them. */

int gbc_load(const uint8_t *r, uint32_t len) {
    (void)len;
    rom = r;
    memset(cram, 0, sizeof cram);
    cram_dirty = serial_n = started = 0;
    size_t sz = 0;
    gb_apu_init();
    memset(&gb, 0, sizeof gb);
    if (gb_init(&gb, rom_read, cram_read, cram_write, failed, 0) != GB_INIT_NO_ERROR || gb_get_save_size_s(&gb, &sz)) return -1;
    cram_size = sz > CRAM_MAX ? CRAM_MAX : (uint32_t)sz;
    has_rtc = rom[0x147] == 0x0F || rom[0x147] == 0x10;
    gb_init_lcd(&gb, line);
    gb_init_serial(&gb, serial_tx, 0);
    started = 1;
    return 0;
}
void gbc_frame(uint8_t joy, int draw) {
    gb.direct.joypad = (uint8_t)~((joy & GB_A ? 1 : 0) | (joy & GB_B ? 2 : 0) | (joy & GB_SELECT ? 4 : 0) | (joy & GB_START ? 8 : 0) |
                                  (joy & GB_RIGHT ? 16 : 0) | (joy & GB_LEFT ? 32 : 0) | (joy & GB_UP ? 64 : 0) | (joy & GB_DOWN ? 128 : 0));
    gb.display.lcd_draw_line = draw ? line : 0;
    gb.gb_frame = false;
    uint32_t c0 = counter();
    steps_due = (int)(((c0 + FRAME_T) >> 13) - (c0 >> 13)); steps_done = 0;
    while (!gb.gb_frame) {
        for (int i = 0; i < STEPS_PER_CHUNK && !gb.gb_frame; i++) __gb_step_cpu(&gb);
        sync();
    }
    for (; steps_done < steps_due; steps_done++) gb_apu_frame_seq();
}
uint8_t *gbc_sram(uint32_t *size) { *size = cram_size; return cram_size ? cram : 0; }
int gbc_dirty(void) { int d = cram_dirty; cram_dirty = 0; return d; }
uint8_t *gbc_rtc(void) { return has_rtc ? gb.rtc_real.bytes : 0; }
const uint8_t *gbc_serial(int *n) { *n = serial_n; return serial_out; }
