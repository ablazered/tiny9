#ifndef CHIP8_H
#define CHIP8_H
#include <stdint.h>

enum { C8_CHIP8 = 0, C8_SCHIP = 1, C8_XOCHIP = 2 };

/* The quirk bits use the Octo names. */
enum {
    C8_Q_SHIFT_VX = 1,    /* 8xy6/8xyE shift VX in place (ignore VY) */
    C8_Q_KEEP_I = 2,       /* Fx55/Fx65 leave I unchanged (otherwise I += x+1) */
    C8_Q_JUMP_VX = 4,      /* Bnnn jumps to nnn + V[high nibble of nnn] instead of nnn + V0 */
    C8_Q_VBLANK = 8,       /* Dxyn ends the instructions of the current frame */
    C8_Q_CLIP = 16,
    C8_Q_LOGIC_VF0 = 32    /* 8xy1/2/3 set VF to 0 */
};

enum { C8_KEY_NONE = 255, C8_NKEYMAP = 6 };    /* order of keys[]: LEFT RIGHT UP DOWN A B, each mapped to a hex key 0..15 */

typedef struct {
    uint8_t platform;                  /* C8_CHIP8 / C8_SCHIP / C8_XOCHIP, informational */
    uint16_t flags;
    uint16_t tps;                      /* instructions per 60 Hz frame */
    uint8_t keys[C8_NKEYMAP];
    uint16_t colors[4];               /* RGB565: the background, plane 1, plane 2, both */
} chip8_quirks;

/* Cart body (type 3, target "chip8"): 20-byte header followed by the ROM. */
enum { C8_HDR = 20, C8_HDR_VER = 1, C8_ROM_MAX = 65024 };

typedef struct {
    uint8_t ram[65536];
    uint8_t px[128 * 64];              /* bit 0 = plane 1, bit 1 = plane 2, row stride = hires ? 128 : 64 */
    uint8_t v[16], rpl[16], pattern[16];
    uint16_t stack[16];
    uint16_t pc, i;
    uint8_t sp, dt, st, plane, hires, pitch, audio_set;
    uint8_t two_planes;                /* Fx01 selected plane 2 after the last reset: the picture has four colors */
    uint8_t halted;                    /* 0 running, 1 exit (00FD / 0000), 2 fault */
    uint8_t wait_reg;                  /* 0xFF = not waiting, else the register of Fx0A */
    uint16_t keys;
    uint16_t fault_op, fault_pc;
    uint8_t dirty;
    chip8_quirks q;
} chip8_m;
extern chip8_m c8;
extern uint32_t *chip8_probe;

chip8_quirks chip8_defaults(int platform);
void chip8_load(const uint8_t *rom, uint32_t len, const chip8_quirks *q);
void chip8_cart_file(int platform);             /* the next chip8_cart_start takes a plain ROM file for this platform (C8_CHIP8 .. C8_XOCHIP) */
int chip8_load_body(const uint8_t *body, uint32_t len);                     /* header + ROM, returns 0 (ok) or -1 (bad) */
int chip8_loaded(void);
uint8_t *chip8_cart_buffer(uint32_t len);                                   /* buffer for the host to write a body of len bytes, 0 if len does not fit */
int chip8_cart_start(uint32_t len);                                         /* starts the body in the cart buffer, returns 0 (ok) or -1 (bad or too long) */
int c8_buzz_hz(void);
void c8_hex4(char *dst, unsigned v);                                        /* 4 uppercase hex digits, no terminator */
void c8_rpl_rom(const uint8_t *rom, uint32_t len);
void c8_rpl_load(void);
void c8_rpl_store(void);
void chip8_reset(void);
void chip8_step(void);
void chip8_frame(void);
void chip8_set_keys(uint16_t held);

void c8_font_init(void);
void c8_clear(void);
void c8_set_hires(int on);
void c8_scroll(int dx, int dy);
void c8_sprite(int x, int y, int n);

#endif
