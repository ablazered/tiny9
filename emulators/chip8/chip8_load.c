#include "chip8.h"
#include "plat.h"

static const uint8_t *rom_ptr;
static uint32_t rom_len;

int chip8_loaded(void) { return rom_ptr != 0; }

chip8_quirks chip8_defaults(int platform) {
    chip8_quirks q = { (uint8_t)platform, 0, 100, { 4, 6, 2, 8, 5, 0 }, { 0x9B20, 0xFE60, 0xFB20, 0x6100 } };   /* Key map order: LEFT RIGHT UP DOWN A B. */
    switch (platform) {
    case C8_CHIP8: q.flags = C8_Q_CLIP | C8_Q_LOGIC_VF0 | C8_Q_VBLANK; q.tps = 15; break;
    case C8_SCHIP: q.flags = C8_Q_SHIFT_VX | C8_Q_KEEP_I | C8_Q_JUMP_VX | C8_Q_CLIP; q.tps = 30; break;
    default: break;
    }
    return q;
}

void chip8_reset(void) {
    chip8_quirks q = c8.q;
    p_zero(&c8, sizeof c8);
    c8.q = q;
    c8_font_init();
    p_copy(&c8.ram[0x200], rom_ptr, rom_len);
    c8.pc = 0x200;
    c8.plane = 1;
    c8.pitch = 64;
    c8.wait_reg = 0xFF;
    c8.dirty = 1;
    c8_rpl_load();
}

void chip8_load(const uint8_t *rom, uint32_t len, const chip8_quirks *q) {
    rom_ptr = rom;
    rom_len = len > C8_ROM_MAX ? C8_ROM_MAX : len;
    c8_rpl_rom(rom_ptr, rom_len);
    c8.q = q ? *q : chip8_defaults(C8_XOCHIP);
    chip8_reset();
}

int chip8_load_body(const uint8_t *b, uint32_t len) {
    if (len <= C8_HDR || b[0] != C8_HDR_VER || b[1] > C8_XOCHIP) return -1;
    chip8_quirks q = { b[1], (uint16_t)(b[2] | b[3] << 8), (uint16_t)(b[4] | b[5] << 8), { 0 }, { 0 } };
    for (int k = 0; k < 4; k++) q.colors[k] = (uint16_t)(b[12 + 2 * k] | b[13 + 2 * k] << 8);
    if (!q.tps) return -1;
    for (int k = 0; k < C8_NKEYMAP; k++) {
        if (b[6 + k] > 15 && b[6 + k] != C8_KEY_NONE) return -1;
        q.keys[k] = b[6 + k];
    }
    chip8_load(b + C8_HDR, len - C8_HDR, &q);
    return 0;
}
