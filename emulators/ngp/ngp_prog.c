#include "../common/notes.h"
#include "ngp_prog.h"
#include "plat.h"

enum { READ_CHUNK = 1 << 16 };
extern const char ng_bios_notes[];                   /* made by tools/mk_bios.py: the license of the BIOS */
extern const int ng_bios_notes_len;
enum { BIOS_NOTES_MAX = 2048, BIOS_LEN = 1 << 16 };
static uint8_t notes[NP_NOTES_MAX + BIOS_NOTES_MAX], own_bios[BIOS_LEN];
static int loaded, running, restored, threshold, fresh, handed;
static uint32_t rom_at;
static int raw_file;
static const char *err;

uint8_t *np_buffer(int len) { if (len < 0 || len > NG_CHIP + NP_HDR + NP_NOTES_MAX) return 0; handed = 1; return ng_rom_buffer(); }
void np_file(void) { raw_file = 1; }
static int read_cart(uint32_t at, uint8_t *to, int n) {
    while (n) {
        const int k = p_cart_read((int)at, to, n < READ_CHUNK ? n : READ_CHUNK);
        if (k <= 0) return -1;
        at += (uint32_t)k; to += k; n -= k;
    }
    return 0;
}
int ng_rom_read(uint32_t at, uint8_t *to, int n) { return read_cart(rom_at + at, to, n); }
const char *np_error(void) { return err; }
int np_loaded(void) { return loaded; }
int np_notes_open(void) { return loaded && nt_open(); }
static int fail(const char *why) { err = why; return -1; }
/* A player's own BIOS is a 64 KB file bios.ngp. After one opening it stays in the store as data cart "bios", and every game starts with it. */
static void find_bios(void) {
    int n = 0;
    while (n < BIOS_LEN) { const int k = p_file_read("bios", n, own_bios + n, BIOS_LEN - n); if (k <= 0) break; n += k; }
    ng_use_bios(n == BIOS_LEN ? own_bios : ng_bios);
}
int np_start(int len) {
    const int raw = raw_file, given = handed;
    uint8_t h[NP_HDR], *mem = ng_rom_buffer();
    uint32_t rom = (uint32_t)len, nn = 0, id = 2166136261u;
    loaded = 0; err = 0; handed = raw_file = 0; rom_at = 0;
    if (len < 64) return fail("bad cartridge");
    if (raw && len == BIOS_LEN) { err = "This is a BIOS. As bios.ngp it is used by every game"; return 0; }
    if (!raw) {
        if (given) p_copy(h, mem, NP_HDR); else if (read_cart(0, h, NP_HDR)) return fail("the cartridge cannot be read");
        rom = (uint32_t)h[4] | (uint32_t)h[5] << 8 | (uint32_t)h[6] << 16 | (uint32_t)h[7] << 24;
        nn = (uint32_t)h[12] | (uint32_t)h[13] << 8;
        if (h[0] != 1 || nn > NP_NOTES_MAX || rom > NG_ROM_MAX || (uint32_t)len != NP_HDR + rom + nn) return fail("bad cartridge");
        rom_at = NP_HDR;
        if (given) p_copy(notes, mem + NP_HDR + rom, nn); else if (nn && read_cart(NP_HDR + rom, notes, (int)nn)) return fail("the cartridge cannot be read");
    }
    if (given && rom > NG_CHIP) return fail("bad cartridge");
    if (!given && rom <= NG_CHIP && read_cart(rom_at, mem + rom_at, (int)rom)) return fail("the cartridge cannot be read");
    threshold = raw || h[1] & 1;
    find_bios();
    if (ng_load(rom_at, rom)) return fail(ng_error());
    for (uint32_t i = 0; i < 0x4000 && i < rom; i++) id = (id ^ flash_rd(0x200000 + i)) * 16777619u;
    const int bn = ng_bios_notes_len < BIOS_NOTES_MAX ? ng_bios_notes_len : BIOS_NOTES_MAX;
    p_copy(notes + nn, ng_bios_notes, (unsigned)bn);
    nt_set((const char *)notes, raw ? 0 : (int)nn + bn);
    save_open(id ^ rom); scr_open(); snd_reset();
    loaded = 1; running = restored = 0; fresh = 0;
    return 0;
}
void np_update(const uint8_t *b, const uint8_t *nav) {
    if (!loaded) return;
    if (nt_open()) { nt_update(nav); return; }
    if (!restored) { restored = save_restore(); return; }
    if (!running) { running = ng_boot(); return; }
    const uint8_t pad = (uint8_t)(b[2] * NG_UP | b[3] * NG_DOWN | b[0] * NG_LEFT | b[1] * NG_RIGHT | b[4] * NG_A | b[5] * NG_B | b[8] * NG_OPTION);
    const int show = p_late() <= 1;
    ng_frame(pad, show);
    snd_frame();
    if (show) fresh |= scr_picture();
    save_flush();
}
/* An unchanged picture is redrawn periodically because the player can change the picture mode in the menu. */
void np_draw(void) { static int same; if (fresh || ++same > 30) { fresh = same = 0; if (running) scr_draw(threshold); } }
