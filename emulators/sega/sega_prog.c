/* Sega cart. The body is a 16-byte header, the ROM and the notices, or an unmodified ROM file. */
#include "../common/notes.h"
#include "plat.h"
#include "sega_prog.h"
#include "sega_save.h"
#include "sega_screen.h"

enum { SAVE_EVERY = 60, REDRAW = 10, READ_CHUNK = 1 << 16, SKIP_EVERY = 2, BEHIND_HOLD = 20 };
static uint8_t body[SP_BODY_MAX];
static int loaded, threshold, frames, behind, since_picture, since_draw, fresh, handed;     /* handed: the host filled the body through sp_buffer. Otherwise the cart is read in ranges. */
static int file_kind = -1;                                                       /* A value of 0 or more means that the next body is a ROM file for the machine with this number. */
static const char *err;

uint8_t *sp_buffer(int len) { if (len < 0 || len > SP_BODY_MAX) return 0; handed = 1; return body; }
static int read_body(int len) {
    if (len < 1 || len > SP_BODY_MAX) return -1;
    for (int at = 0; at < len;) {
        const int n = p_cart_read(at, body + at, len - at < READ_CHUNK ? len - at : READ_CHUNK);
        if (n <= 0) return -1;
        at += n;
    }
    return 0;
}
const char *sp_error(void) { return err; }
int sp_loaded(void) { return loaded; }
int sp_notes_open(void) { return loaded && nt_open(); }
int sp_file(int kind) { if (kind < SG_SMS || kind > SG_1000) return -1; file_kind = kind; return 0; }
static int fail(const char *why) { err = why; return -1; }
int sp_start(int len) {
    const int raw = file_kind, given = handed;
    loaded = 0; err = 0; handed = 0; file_kind = -1;
    if (!given && read_body(len)) return fail("the cartridge cannot be read");
    uint32_t rom = (uint32_t)len, notes = 0;
    int kind = raw, pal = 0;
    if (raw < 0) {
        if (len < SP_HDR || body[0] != 1) return fail("bad cartridge");
        rom = (uint32_t)body[4] | (uint32_t)body[5] << 8 | (uint32_t)body[6] << 16 | (uint32_t)body[7] << 24;
        notes = (uint32_t)body[12] | (uint32_t)body[13] << 8;
        if (notes > SP_NOTES_MAX || rom > SP_BODY_MAX || (uint32_t)len != SP_HDR + rom + notes) return fail("bad cartridge");
        kind = body[2]; pal = body[1] >> 1 & 1;
    }
    threshold = raw < 0 && body[1] & 1;
    if (sg_load(raw < 0 ? body + SP_HDR : body, rom, kind, pal)) return fail(sg_error());
    nt_set((const char *)body + SP_HDR + rom, (int)notes);
    p_set_fps(pal ? 50 : 60);
    sv_open(); ss_open(); sp_sound_reset(pal ? 50 : 60);
    loaded = 1; frames = 0; behind = since_picture = since_draw = 0; fresh = 0;
    return 0;
}
void sp_update(const uint8_t *b, const uint8_t *nav) {
    if (!loaded) return;
    if (nt_open()) { nt_update(nav); return; }
    const int pad = b[2] * SG_UP | b[3] * SG_DOWN | b[0] * SG_LEFT | b[1] * SG_RIGHT | b[5] * SG_B1 | b[4] * SG_B2 | b[8] * SG_PAUSE;
    if (p_late() >= 2) behind = BEHIND_HOLD; else if (behind > 0) behind--;
    const int show = !behind || ++since_picture >= SKIP_EVERY;
    sp_pump();
    sg_frame(pad, show);
    sp_sound();
    if (show) {
        since_picture = 0;
        /* An unchanged picture is redrawn from time to time because the player may have changed the picture mode. */
        if (vdp_new_picture()) { ss_picture(); fresh = 1; since_draw = 0; } else if (++since_draw >= REDRAW) { fresh = 1; since_draw = 0; }
    }
    if (++frames % SAVE_EVERY == 0) sv_flush();
}
void sp_draw(void) { if (fresh) { fresh = 0; ss_draw(threshold); } if (loaded && !nt_open()) sp_pump(); }
