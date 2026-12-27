#include "chip8.h"
#include "plat.h"
#include "../nocart.h"

enum { BTN_COUNT = C8_NKEYMAP };

static uint8_t cart[C8_HDR + C8_ROM_MAX];
static uint8_t paused, redraw, tone_frames;
enum { TONE_CHUNK = 4 };                        /* Frames per tone. The engine cannot cut a tone short, so the sound is played in pieces. */

static const uint8_t BTN_MASK[BTN_COUNT] = { 1 << 0, 1 << 1, 1 << 2, 1 << 3, 1 << 4, 1 << 5 };
enum { PAD_B = 1 << 5, PAD_START = 1 << 6, PAD_SELECT = 1 << 7 };

uint8_t *chip8_cart_buffer(uint32_t len) { return len <= sizeof cart ? cart : 0; }
static int file_platform = -1;                  /* A value >= 0 means that the next cart body is a raw ROM file for this platform (the host called cart_file). */
void chip8_cart_file(int platform) { file_platform = platform; }
int chip8_cart_start(uint32_t len) {
    const int platform = file_platform;
    file_platform = -1;
    if (len > sizeof cart) return -1;
    int e = 0;
    if (platform >= 0) { const chip8_quirks q = chip8_defaults(platform); chip8_load(cart, len, &q); }
    else e = chip8_load_body(cart, len);
    paused = 0; redraw = 1;
    return e;
}

/* 2 bits per pixel if c8.two_planes (bit 0: plane 1, bit 1: plane 2). Handles 8 pixels at a time because byte loops are too slow under wasm3. */
static uint8_t bmp[96 * 192] __attribute__((aligned(4)));
static uint64_t widen[256];                                 /* Per 8 pixels (bit 7 = first): 8*k fields of d bits, 1 in the fields of a set pixel. The values of k and d are in widen_kd. */
static int widen_kd;
enum { REDRAW = 10 };                                       /* frames: the player may change the picture mode of a still color picture */
static uint8_t still_frames;

/* Colors 0..3 as bytes B G R 0. The default threshold mode shows luminance below 96 as black, so colors 1, 2 and 3 appear black. */
static const uint8_t PALETTE[16] = { 255, 255, 255, 0,   0, 0, 0, 0,   90, 90, 90, 0,   55, 55, 55, 0 };

static unsigned plane_bits(uint64_t bytes) { return (unsigned)(((bytes & 0x0101010101010101u) * 0x8040201008040201u) >> 56); }

static void render(void) {
    int k = !c8.hires ? 4 : p_height() < 192 ? 2 : 3, w = c8.hires ? 128 : 64, h = c8.hires ? 64 : 32, d = c8.two_planes ? 2 : 1, n = k * d, stride = w / 8 * n;
    if (widen_kd != (k << 2 | d)) {
        unsigned fields = 0;
        for (int i = 0; i < k; i++) fields |= 1u << (i * d);
        for (int m = 0; m < 256; m++) {
            uint64_t v = 0;
            for (int b = 0; b < 8; b++) if (m & (0x80 >> b)) v |= (uint64_t)fields << ((7 - b) * n);
            widen[m] = v;
        }
        widen_kd = k << 2 | d;
    }
    for (int y = 0; y < h; y++) {
        uint8_t *row = &bmp[y * k * stride];
        const uint8_t *src = &c8.px[y * w];
        for (int g = 0; g < w / 8; g++, src += 8) {
            uint64_t any;
            __builtin_memcpy(&any, src, 8);
            const uint64_t v = any ? widen[plane_bits(any)] | widen[plane_bits(any >> 1)] << 1 : 0;
            uint8_t *to = row + g * n;
            for (int j = 0; j < n; j++) to[j] = (uint8_t)(v >> ((n - 1 - j) * 8));
        }
        for (int r = 1; r < k; r++) {
            uint32_t *to = (uint32_t *)(row + r * stride);
            const uint32_t *from = (const uint32_t *)row;
            for (int i = 0; i < stride / 4; i++) to[i] = from[i];
        }
    }
    const int x = (p_width() - w * k) / 2, y = (p_height() - h * k) / 2;
    p_cls(1);
    p_color(1);
    if (d == 2) p_blit_pal2(bmp, w * k, h * k, x, y, PALETTE);
    else p_blit(bmp, w * k, h * k, x, y);
    if (p_realcolors()) for (int r = 0; r < h; r++) {
        static uint16_t line[384 * 4];
        const uint8_t *src = &c8.px[r * w];
        for (int i = 0; i < w * k * k; i++) line[i] = c8.q.colors[src[i % (w * k) / k] & 3];
        p_colors(line, w * k, k, x, y + r * k);
    }
}

void c8_hex4(char *d, unsigned v) { for (int i = 3; i >= 0; i--) *d++ = "0123456789ABCDEF"[(v >> (i * 4)) & 15]; }

static char *fill_hole(char *s, unsigned v) {
    while (*s != '_') s++;
    c8_hex4(s, v);
    return s + 4;
}

static const char *const C8_TEXT[9][3] = {
    { "Bad opcode ____ at ____", "Program ended. SELECT: restart", "PAUSE: START resume, SELECT restart" },
    { "Ошибка команды ____ по адресу ____", "Программа завершена. SELECT - заново", "ПАУЗА: START - дальше, SELECT - заново" },
    { "Помилка команди ____ за адресою ____", "Програму завершено. SELECT - заново", "ПАУЗА: START - далі, SELECT - заново" },
    { "指令错误 ____，地址 ____", "程序已结束。SELECT：重新开始", "暂停：START 继续，SELECT 重来" },
    { "Instrucción errónea ____ en ____", "Programa terminado. SELECT: reiniciar", "PAUSA: START sigue, SELECT reinicia" },
    { "Instrução errada ____ em ____", "Programa terminado. SELECT: reiniciar", "PAUSA: START continua, SELECT reinicia" },
    { "Falscher Befehl ____ bei ____", "Programm beendet. SELECT: neu", "PAUSE: START weiter, SELECT neu" },
    { "Instruction erronée ____ à ____", "Programme terminé. SELECT : relancer", "PAUSE : START reprend, SELECT relance" },
    { "命令エラー ____（番地 ____）", "プログラム終了。SELECTで最初から", "一時停止：STARTで再開、SELECTでやり直し" },
};

static void c8_line(const char *s, int x, int y) { p_text(s, x, y); }

static void overlay(void) {
    if (!chip8_loaded()) { nocart_draw(c8_line, "CHIP-8", 8, 4, 14); return; }
    const char *const *t = C8_TEXT[nocart_lang()];
    if (c8.halted == 2) {
        char m[64];
        int n = 0;
        while (t[0][n]) { m[n] = t[0][n]; n++; }
        m[n] = 0;
        fill_hole(fill_hole(m, c8.fault_op), c8.fault_pc);
        p_text(m, 8, 4);
    } else if (c8.halted == 1) p_text(t[1], 8, 4);
    else if (paused) p_text(t[2], 8, 4);
}

static int pattern_bit(int i) { i &= 127; return c8.pattern[i >> 3] >> (7 - (i & 7)) & 1; }

/* XO-CHIP plays a 128-bit pattern at 4000*2^((pitch-64)/48) Hz. The tone frequency is estimated from the rising edges. No pattern: 440 Hz. */
int c8_buzz_hz(void) {
    if (!c8.audio_set) return 440;
    int edges = 0;
    for (int i = 0; i < 128; i++) edges += pattern_bit(i) && !pattern_bit(i - 1);
    int64_t rate = 4000;
    for (int s = c8.pitch - 64; s > 0; s--) rate = rate * 66487 / 65536;
    for (int s = 64 - c8.pitch; s > 0; s--) rate = rate * 65536 / 66487;
    return (int)(rate * edges / 128);
}

static void sound(void) {
    if (tone_frames) tone_frames--;
    if (!c8.st || tone_frames) return;
    int hz = c8_buzz_hz();
    if (!hz) return;
    tone_frames = c8.st < TONE_CHUNK ? c8.st : TONE_CHUNK;
    p_tone(hz, tone_frames * 17 + 17);
}

static void init(void) {
    p_set_scale(1);
    p_set_fps(60);
    redraw = 1;
}

static void update(void) {
    if (!chip8_loaded()) { if (p_btnp(PAD_B)) nocart_leave(); return; }
    if (p_btnp(PAD_SELECT)) { chip8_reset(); paused = 0; redraw = 1; }
    if (p_btnp(PAD_START) && !c8.halted) { paused = !paused; redraw = 1; }
    if (paused || c8.halted) { tone_frames = 0; return; }
    uint16_t held = 0;
    for (int b = 0; b < BTN_COUNT; b++)
        if (c8.q.keys[b] != C8_KEY_NONE && p_btn(BTN_MASK[b])) held |= (uint16_t)(1u << c8.q.keys[b]);
    chip8_set_keys(held);
    chip8_frame();
    sound();
    if (c8.halted) redraw = 1;
}

static void draw(void) {
    static int colors;
    if (colors != p_realcolors()) { colors = !colors; redraw = 1; }
    if (chip8_loaded() && (c8.dirty || (c8.two_planes && ++still_frames >= REDRAW))) redraw = 1;
    if (!redraw) return;
    if (chip8_loaded()) render(); else p_cls(0);
    p_color(!chip8_loaded());
    overlay();
    c8.dirty = 0; redraw = 0; still_frames = 0;
}

#ifdef __wasm__
TC_EXPORT("init") void c8_init(void) { init(); }
TC_EXPORT("update") void c8_update(void) { update(); }
TC_EXPORT("draw") void c8_draw(void) { draw(); }
TC_EXPORT("cart_file") int c8_cart_file(int kind) { if (kind < 0 || kind > C8_XOCHIP) return 1; chip8_cart_file(kind); return 0; }      /* The platform number is the position of the file type in the list "ch8 sc8 xo8" in pack.sh. */
TC_EXPORT("cart_buffer") uint8_t *c8_cart_buffer(int len) { return len < 0 ? 0 : chip8_cart_buffer((uint32_t)len); }
TC_EXPORT("cart_start") int c8_cart_start(int len) { return chip8_cart_start((uint32_t)len); }
#else
const tc_program chip8_program = { init, update, draw };
#endif
