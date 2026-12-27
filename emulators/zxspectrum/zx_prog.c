#include "zx_prog.h"
#include "zx_keys.h"
#include "zx_notes.h"
#include "plat.h"

enum { SLICE_T = 58333 };           /* T-states in 1/60 s at 3.5 MHz. */
static uint8_t body[ZP_BODY_MAX];
static int loaded, third, ups, behind, skipped;
static const char *err;
/* Key script that types LOAD "" (J, SYMBOL SHIFT + P twice, ENTER) after the ROM starts. */
static const uint16_t LOAD_SCRIPT[] = { 40, 8, 33, 255, 54, 8, 36, 25, 68, 8, 36, 25, 82, 8, 30, 255 };

static const uint8_t *rom;
static const char *rom_notes;
static int rom_notes_len, file_kind = -1;
static char notes_all[ZP_ROM_NOTES_MAX + ZP_NOTES_MAX];
/* Keys for a user file: O P Q A SPACE Z 1 2 ENTER. Kempston is always on. */
static const uint8_t FILE_KEYS[9] = { 26, 25, 10, 5, 35, 1, 15, 16, 30 };

void zp_set_rom(const uint8_t *r, const char *notes, int n) { rom = r; rom_notes = notes; rom_notes_len = n > ZP_ROM_NOTES_MAX ? ZP_ROM_NOTES_MAX : n; }
void zp_file(int kind) { file_kind = kind; }
uint8_t *zp_buffer(int len) { return len < 0 || len > ZP_BODY_MAX ? 0 : body; }
const char *zp_error(void) { return err; }
int zp_loaded(void) { return loaded; }
int zp_notes_open(void) { return loaded && zn_open(); }
int zp_start(int len) {
    const int raw = file_kind;
    file_kind = -1;
    loaded = 0; err = 0; ups = behind = skipped = 0;
    if (!rom) { err = "no ROM in this build"; return -1; }
    if (raw >= 0 ? len < 0 || raw > ZP_Z80 : len < ZP_HDR || body[0] != 2 || body[1] > ZP_Z80) { err = "bad cartridge"; return -1; }
    uint32_t notes = raw >= 0 ? 0 : (uint32_t)body[14] | (uint32_t)body[15] << 8;
    if (notes > ZP_NOTES_MAX || (raw < 0 && notes > (uint32_t)len - ZP_HDR)) { err = "bad cartridge"; return -1; }
    const int kind = raw >= 0 ? raw : body[1];
    const uint8_t *file = body + (raw >= 0 ? 0 : ZP_HDR);
    uint32_t n = (uint32_t)len - (raw >= 0 ? 0 : ZP_HDR) - notes;
    p_copy(notes_all, rom_notes, (unsigned)rom_notes_len);
    p_copy(notes_all + rom_notes_len, body + len - notes, notes);
    zn_set(notes_all, rom_notes_len + (int)notes);
    zx_init(rom, 1);
    zk_set_map(raw >= 0 ? FILE_KEYS : body + 4);
    zk_script(0, 0);
    if (kind == ZP_TAP) {
        zx_tape_set(file, n);
        if (raw >= 0 || body[2] & 1) zk_script(LOAD_SCRIPT, 16);
    } else if (kind == ZP_SNA ? zx_load_sna(file, n) : zx_load_z80(file, n)) { err = "bad snapshot"; return -1; }
    loaded = 1;
    return 0;
}
void zp_update(const uint8_t *buttons, const uint8_t *nav, int osk_toggle) {
    if (!loaded) return;
    if (zn_open()) { zn_update(nav); return; }
    ups++;
    if (osk_toggle) zk_osk_toggle();
    zk_frame(buttons, nav);
    zx_begin_slice();
    zx_run(SLICE_T + (++third == 3 ? 1 : 0));
    if (third == 3) third = 0;
}

/* Skips every second draw while the machine is late. The only sign of lateness is several updates before one draw (tc_advance in core/sys.c). */
int zp_draw_now(void) {
    if (ups >= 2) behind = 12; else if (behind) behind--;
    ups = 0;
    int skip = behind && !skipped;
    skipped = skip;
    return !skip;
}
