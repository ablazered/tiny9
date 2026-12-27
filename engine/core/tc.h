/* Tiny 1-bit graphics core. Color 0 = paper, 1 = ink. */
#ifndef TC_H
#define TC_H
#include <stdint.h>
#include <stddef.h>

#include "board.h"

static inline int tc_coord(int v) { return v > 1 << 28 ? 1 << 28 : v < -(1 << 28) ? -(1 << 28) : v; }      /* clamps a coordinate or size coming from a WASM program */
static inline int tc_phys_w(void) { return tc_board_now()->w; }
static inline int tc_phys_h(void) { return tc_board_now()->h; }
static inline int tc_phys_stride(void) { return tc_board_stride(); }
static inline int tc_phys_bytes(void) { return tc_board_bytes(); }

/* Sprite: 1 bit/pixel, rows packed MSB-first and padded to a byte. mask (optional, same layout): 1 = pixel drawn, 0 = transparent. */
typedef struct {
    uint16_t w, h;
    const uint8_t *bits;
    const uint8_t *mask;
} tc_sprite;

enum {
    TC_FLIP_X = 1,
    TC_FLIP_Y = 2,
    TC_ROT_SHIFT = 2,      /* bits 2..3: clockwise 90-degree turns */
    TC_ROT_MASK = 3 << 2,
    TC_OPAQUE = 16
};

enum { TC_FONTS = 3 };   /* font ids: 0 = 6x10 (the default), 1 = 6x12, 2 = 8x16 */
enum { TC_FONT_SHEET = 3, TC_FONT_SHEET_MAX_W = 8, TC_FONT_SHEET_MAX_H = 32 };   /* Id 3: the program's own font from a sheet (font_sheet). Selectable only while a sheet font is set. */

int tc_set_screen(int w, int h);         /* Sets the logical size (0 = ok, -1 = too big), centered at a whole scale. Resets clip, camera and pattern and clears the screen. */
void tc_set_border(const uint8_t pat[8]);   /* 8x8 border pattern (set bit = ink, row y is pat[y & 7], anchored to the physical display). tc_set_screen resets the border to paper. */
int tc_set_scale(int s);                 /* s = 1..4: tc_set_screen(physical / s). Returns 0 on success. */
int tc_scale(void);
int tc_width(void);
int tc_height(void);
void tc_present(uint8_t *phys);
void tc_cls(int c);
void tc_color(int c);
int tc_get_color(void);
void tc_camera(int x, int y);
void tc_clip(int x, int y, int w, int h);
void tc_clip_reset(void);
void tc_pset(int x, int y, int c);       /* camera + clip applied, no pattern */
int tc_pget(int x, int y);
void tc_fillp(int id);                   /* 0..8, others ignored */
void tc_fillp_custom(const uint8_t p[8]);
void tc_fillp_opaque(int on);
void tc_fillp_skip(const uint8_t p[8]);  /* 8x8 screen-anchored mask like tc_fillp_custom: a set bit leaves the pixel unchanged under any pattern (default: none) */
void tc_pixel_pat(int x, int y);
const uint8_t *tc_framebuffer(void);
int tc_fb_stride(void);

void tc_hline(int x0, int x1, int y);
void tc_line(int x0, int y0, int x1, int y1);
void tc_line_wide(int x0, int y0, int x1, int y1, int w);
typedef struct { int on, period, phase, joint; } tc_dash;   /* Dashes: on pixels drawn, period - on skipped. phase: position in the period, advanced per call. joint: skip the previous line's last pixel. */
void tc_line_dash(int x0, int y0, int x1, int y1, tc_dash *d);   /* period must be above 0. The fill pattern applies. */
void tc_rect(int x, int y, int w, int h);
void tc_rectfill(int x, int y, int w, int h);
void tc_circ(int cx, int cy, int r);
void tc_circfill(int cx, int cy, int r);

enum { TC_POLY_MAX = 512 };
/* pts = x0, y0, x1, y1, ... (n vertices, those beyond TC_POLY_MAX are ignored). Fills are even-odd and need n >= 3. */
void tc_tri(int x0, int y0, int x1, int y1, int x2, int y2);
void tc_trifill(int x0, int y0, int x1, int y1, int x2, int y2);
void tc_poly(const int32_t *pts, int n, int closed);
void tc_polyfill(const int32_t *pts, int n);

int tc_drawmode(int mode);              /* 0 = ink (default), 1 = xor (ink pixels toggle), 2 = paper (drawn pixels become paper). Other values are ignored. Returns the old mode. */
int tc_dither(int level);                /* 0..16 cells of a screen-anchored 4x4 Bayer matrix pass. 16 = off (default). Returns the old level. tc_set_screen resets the level. */

int tc_sprite_outline(int on);           /* Sprite calls first draw a 1-pixel paper ring around the ink (4 neighbors), in ink drawmode only. Returns the old state. Reset by tc_set_screen. */

void tc_blit(const tc_sprite *s, int x, int y, int flags);

/* angle: 1/65536 turn counter-clockwise. scale: 1/256 (negative mirrors). (cx, cy): center. NULL mask: opaque. The rect must be inside the image. */
typedef struct { const uint8_t *bits, *mask; int stride, x, y, w, h; } tc_image;
void tc_rspr(const tc_image *im, int cx, int cy, int angle, int scale_x, int scale_y, int skip, int color);

int tc_utf8_cut(const char *s, int n);   /* largest m <= n at which the NUL-terminated UTF-8 string s can be cut without splitting a character */
uint32_t tc_utf8_next(const char **p);
int tc_text(const char *s, int x, int y);        /* returns advance width of widest line */
int tc_text_width(const char *s);
int tc_cells(uint32_t cp);               /* cells a character takes in the current font: 2 for a Chinese, Japanese or fullwidth character, else 1 */
int tc_break_ok(uint32_t before, uint32_t after);   /* Returns 1 if a line may break between two adjacent characters. Covers the Chinese and Japanese rules only. The caller handles spaces. */
int tc_text_fit(const char *s, int maxw, char *out, int cap);   /* Copies s to out. Text wider than maxw px is cut and ends in "…". Returns 1 when cut. out needs strlen(s) + 4 bytes, or s is cut to fit cap. */
int tc_text_scaled(const char *s, int x, int y, int sx, int sy);  /* sx and sy are the width and height of each font pixel, clamped to 1..8. Returns the drawn width. */
int tc_font(int id);                     /* Returns the current font id. An id outside 0..TC_FONTS-1 changes nothing. tc_set_screen resets the font to 0. */
void tc_font_custom(const uint8_t *(*glyph)(uint32_t cp), int w, int h);   /* Sets the font TC_FONT_SHEET, or removes it if glyph is NULL. w <= 8, h <= 32. glyph(cp) returns h bytes (bit 7 = leftmost) or NULL (blank). */
int tc_font_w(void);
int tc_font_h(void);
const uint8_t *tc_glyph(uint32_t cp);    /* tc_font_h() bytes, bit 7 = leftmost column. A missing character gives the glyph of '?'. */

/* Wraps len bytes of UTF-8 to w px, draws if draw is set. align: 0 left, 1 center, 2 right. Returns the line count (height: lines * tc_font_h()). */
int tc_textbox(const char *s, int len, int x, int y, int w, int align, int draw);
int tc_text_align(const char *s, int x, int y, int align);      /* Like tc_text, but each line starts at x (align 0), is centered on x (1) or ends at x (2). Returns the right end of the widest line. */
int tc_text_icons(int on);               /* 1: draw button and arrow characters as two-cell console icons. 0: use the font glyphs. <0: only read. Returns the previous state. */
int tc_icon_cell(uint32_t cp, int x, int y, int draw);
int tc_text_step(int px);                /* Sets the glyph advance in px and returns it: 0 for the font width, else 1..32. Glyphs are not cut. */
int tc_text_outline(const char *s, int x, int y, int sx, int sy);

void tc_srand(uint64_t seed);            /* tc_run seeds the generator with tc_host_entropy() before init. A call to srand() in a program replaces that seed. */
void tc_srand_seq(uint64_t seed, uint64_t seq);
uint32_t tc_rand(void);
/* A separate PCG32 stream for system code (the modem): it never touches the program's generator. */
typedef struct { uint64_t state, inc; } tc_pcg;
void tc_pcg_seed(tc_pcg *p, uint64_t seed, uint64_t seq);
uint32_t tc_pcg_next(tc_pcg *p);
void tc_rand_state(tc_pcg *out);
void tc_rand_restore(const tc_pcg *in);
uint32_t tc_rnd(uint32_t n);             /* Uniform in [0,n). Returns 0 if n is 0. */

/* Button state is latched at each update frame. A tap between two frames counts for one frame. A multi-bit mask is true if any button matches. */
enum {
    TC_BTN_LEFT = 1 << 0, TC_BTN_RIGHT = 1 << 1, TC_BTN_UP = 1 << 2, TC_BTN_DOWN = 1 << 3,
    TC_BTN_A = 1 << 4, TC_BTN_B = 1 << 5, TC_BTN_START = 1 << 6, TC_BTN_SELECT = 1 << 7,
    TC_BTN_X = 1 << 8, TC_BTN_Y = 1 << 9,       /* SNES positions: A right, B bottom, X top, Y left. The masks of the first 8 buttons must not change. */
    TC_BTN_ALL = (1 << 10) - 1,
    TC_BTN_MENU = 1 << 10,                      /* Not visible to programs. Releasing MENU opens the menu unless MENU was used in a chord. Hosts without a MENU key use START+SELECT. */
    TC_BTN_COUNT = 10
};
uint32_t tc_input_used(void);            /* Buttons queried by the program by explicit index since tc_run (not through the btn() bit field). Hosts show X and Y only when used. */
void tc_set_buttons(uint32_t mask);
int tc_btn(uint32_t b);
int tc_btnp(uint32_t b);
int tc_btnr(uint32_t b);
/* True on press, then every rate_frames after delay_frames while held (frames, not scaled by fps). rate < 1 counts as 1, delay < 0 as 0. */
int tc_btnrep(uint32_t b, int delay_frames, int rate_frames);
int tc_btnrep_default(uint32_t b);       /* Delay 12 and rate 4 frames at 60 fps, delay 6 and rate 2 at 30 fps. */

/* Every callback may be NULL. */
typedef struct {
    void (*init)(void);                  /* once, from tc_run, after the save cache is loaded */
    void (*update)(void);
    void (*draw)(void);                  /* Runs once per tc_advance with at least one update. tc_present follows. */
} tc_program;
void tc_run(const tc_program *p);
void tc_run_sleep(void (*fn)(void));     /* Sleep callback, called once at the frame boundary before the host writes the hibernation snapshot. tc_run clears the callback. */
enum { TC_FPS_MIN = 30, TC_FPS_MAX = 60 };
int tc_set_fps(int fps);
int tc_fps(void);
int tc_late(void);                       /* Updates run since the last draw, including the current one (1 means on time). */
int tc_clock(void);                      /* Seconds since 1970 from tc_host_unix_time. Returns 0 without a host clock or before 1970, INT32_MAX from 2038. */
int tc_data_read(const char *name, int off, uint8_t *dst, int len);   /* Reads up to len bytes at off from a data cart ("" = start cart). Returns bytes copied (0 past end), -1 on error. */
/* maxlen is in characters, cap includes NUL. tc_kbd_open: -1 if busy. tc_kbd reads once: -1 open or none, -2 canceled, else bytes. */
enum { TC_KBD_DIGITS = 1, TC_KBD_UPPER = 2, TC_KBD_CHARS = 255, TC_KBD_BYTES = 4 * TC_KBD_CHARS + 1 };
int tc_kbd_open(const char *prompt, const char *def, int maxlen, int flags);
int tc_kbd(void *dst, int cap);
/* Takes a code point or a TC_KEY_* value. Input is dropped while the keyboard is not open. */
enum { TC_KEY_BACKSPACE = 8, TC_KEY_TAB = 9, TC_KEY_ENTER = 13, TC_KEY_ESCAPE = 27, TC_KEY_LEFT = 0x110001, TC_KEY_RIGHT, TC_KEY_UP, TC_KEY_DOWN };
int tc_kbd_active(void);
void tc_kbd_key(uint32_t key);
int tc_font_has(uint32_t cp);
uint32_t tc_idle(void);                 /* Host: call when idle until the next frame. Runs Lua GC steps in the spare time and returns their count. Needs tc_host_now_us. */
int tc_advance(uint32_t now_ms);         /* now_ms: host clock. Returns updates run (1 on the first call). Elapsed time is clamped to 250 ms, max 5 updates, the rest is dropped. */
uint32_t tc_frame(void);
/* The core owns the system menu. Programs pause while the menu is open. Without a menu key, holding START+SELECT for 1 s opens the menu. */
void tc_host_menu_request(void);
int tc_host_menu_key(void);              /* Host: return 1 if the host has its own menu key or button. This disables the START+SELECT gesture. The weak default returns 0. */
/* Menu slots are 1..TC_MENU_SLOTS. A NULL or "" label removes a line. Hook buttons: 1 left, 2 right, 16 A/START. Nonzero reopens the menu. */
enum { TC_MENU_SLOTS = 8, TC_MENU_LABEL = 48 };
void tc_menu_item(int slot, const char *label, int mask);   /* mask: the buttons that do not choose the line (1 left, 2 right, 16 A/START) */
void tc_menu_clear(void);
extern int (*tc_menu_item_hook)(int slot, int buttons);
/* Replaces the controls text of the help screen with "KEYS=action" entries. NULL restores the text of the cart. */
void tc_help_set_controls(const char *text);
int tc_has(const char *name);
int tc_has_wasm(const char *name);       /* has() for WASM: excludes Lua-only parts and adds "fast" (spare time in a frame, see tc_program_fast). */
void tc_program_fast(int on);
void tc_request_exit(void);              /* Requests an exit to the shell after the current update. The draw of that call is skipped if the shell replaced the program. */
void tc_defer(void (*fn)(void));         /* Calls fn between frames, after the current update. fn may start another program. Only the last request is kept. */
int tc_volume(void);
void tc_set_volume(int v);
/* Backlight levels are 0..steps-1 (0 is dimmest). Idling dims to 0. The next press only restores the level and is hidden from the program. */
enum { TC_BACKLIGHT_IDLE_MS = 30000, TC_BACKLIGHT_STEPS_MAX = 10 };
int tc_host_backlight_steps(void);       /* Returns 0..TC_BACKLIGHT_STEPS_MAX. Larger values are treated as the maximum. */
void tc_host_backlight_set(int level);
int tc_backlight(void);
void tc_set_backlight(int level);        /* Clamps and stores the level. A backlight dimmed for idling stays dimmed. */
int tc_backlight_dimmed(void);
/* Music and sfx levels (0..10) apply before the overall volume. tc_difficulty() is 0 when the program declares no difficulty names. */
int tc_music_volume(void);
void tc_set_music_volume(int v);
int tc_sfx_volume(void);
void tc_set_sfx_volume(int v);
int tc_difficulty(void);
enum { TC_LANG_EN, TC_LANG_RU, TC_LANG_UK, TC_LANG_ZH, TC_LANG_ES, TC_LANG_PT, TC_LANG_DE, TC_LANG_FR, TC_LANG_JA, TC_LANGS };
enum { TC_LANG_CODE_MAX = 8 };
const char *tc_back_text(void);
int tc_lang(void);
void tc_set_lang(int v);
int tc_lang_code_copy(uint8_t *o, int o_len);   /* Copies the code of tc_lang() and a NUL into o. Returns the code length, or -1 when o_len is under TC_LANG_CODE_MAX. */
const char *tc_lang_code(int v);
const char *tc_lang_name(int v);
int tc_lang_find(const char *tag);       /* Index of a language tag, or -1. Matches the part before '-' or '_', but Chinese only as zh, zh-CN, zh-SG or zh-Hans*. */
int tc_difficulty_used(void);
int tc_difficulty_next_game(void);       /* 1 when the game did not read difficulty() within 1 s of a change. The menu row then says "next game". */
int tc_difficulty_count(void);           /* Number of declared difficulty names: 0 or 2..5. */
void tc_set_difficulty(int i);           /* Clamps to 0..count-1 and stores the value for this program id. No effect without difficulty names. */
/* Declared hints take TC_HINTS_ZONE_H bottom rows of the screen. tc_hints_add cuts labels to 2 words and returns -1 for an unknown key. */
enum { TC_HINTS_PIN = 2 };
enum { TC_HINTS_ZONE_H = 12 };
void tc_hints_begin(void);
int tc_hints_add(const char *key, const char *label);
void tc_hints_show(int flags);
int tc_hints_zone_logical(void);         /* logical rows of the zone: TC_HINTS_ZONE_H if the program declares hints and the display is taller than the zone, else 0 */
int tc_hints_zone(void);
int tc_game_h(void);
int tc_hints_visible(void);
int tc_hints_called(void);
const char *tc_hints_long(void);         /* the first label given with more than 2 words, or NULL */
int tc_hints_enabled(void);
void tc_set_hints_enabled(int on);
/* Entry 0 is the board's own ink and paper pair. A board without color always uses entry 0. */
int tc_colors_available(void);
int tc_color_count(void);
int tc_colors(void);
void tc_set_colors(int idx);                   /* An index out of range selects entry 0. The choice is stored. */
const char *tc_color_name(int idx, int language);
void tc_color_entry(int idx, uint32_t *ink, uint32_t *paper);   /* colors as 0xRRGGBB */
uint32_t tc_color_ink(void);
uint32_t tc_color_paper(void);
/* tc_battery_percent returns -1 without board voltages or a host reading, and on the charger. */
int tc_battery_percent(void);
int tc_battery_low(void);
int tc_battery_charging(void);
/* 1 or 0 if the host knows whether the cell is charging. -1 (weak default): the board's charging_mv threshold decides. */
int tc_host_battery_charging(void);
int tc_button_icon(int b, int x, int y); /* Wide button icon, 2 font cells. b is a button index 0..9, 10 left/right, 11 up/down or 12 d-pad. Returns the width. */
/* Restart repeats the last tc_run, tc_run_lua, tc_run_wasm or tc_cart_launch call. The bytes passed to that call must stay valid during the run. */
void tc_restart_program(void);
void tc_host_exit_to_shell(void);
/* Ways to add a game. Weak defaults: can_listen 1, can_receive 0, listen does nothing. receive_open is called between frames and exits the launcher. */
int tc_host_can_listen(void);
void tc_host_listen(void);
int tc_host_can_receive(void);
void tc_host_receive_open(void);
enum { TC_RX_FILE_ACTIVE, TC_RX_FILE_DONE, TC_RX_FILE_REFUSED };
enum { TC_RXR_NONE, TC_RXR_NAME, TC_RXR_BIG, TC_RXR_ROOM, TC_RXR_NOT_CART, TC_RXR_NO_PROG, TC_RXR_TOO_NEW, TC_RXR_DECLINED, TC_RXR_FAILED, TC_RXR_BUSY, TC_RXR_COUNT };
typedef struct { char name[64]; uint32_t done, total; uint8_t state, reason; } tc_rx_file;
typedef struct {
    const char *ssid, *password;     /* ssid is NULL until the network is up */
    const char *address;             /* what to open in the browser, an address in the form http://a.b.c.d */
    const tc_rx_file *files;
    int nfiles;
    int ask;                         /* index of the file with machine code that waits for the user's consent (A installs, B does not), or -1 */
} tc_rx_view;
/* These functions exist only when TC_RECEIVE_SCREEN is not 0. */
void tc_receive_draw(const tc_rx_view *v);
const char *tc_receive_reason(int reason, int lang);
/* QR code (level M, versions 1-3, up to 42 bytes), one byte per module by rows, 1 = dark. cap >= side^2. Returns the side, or 0 if no fit. */
int tc_qr_encode(const char *text, uint8_t *modules, int cap);
int tc_host_volume_load(void);           /* Saved volume 0..10, or -1 (weak default) for none. Called once, in the first tc_run. */
void tc_host_volume_store(int v);
int tc_host_setting_load(const char *key, int max);   /* host setting by name ("music", "sfx", "diff:<program id>"): 0..max, or -1 (weak default) for none */
void tc_host_setting_store(const char *key, int v);
/* Inversion is applied in tc_present (border too), not to the frame buffer. Shown = program XOR user setting. tc_run turns the program's off. */
int tc_invert(int mode);                 /* program setting: 0 off, > 0 on, < 0 toggle. Returns the new state (0/1). */
int tc_user_invert(void);
void tc_set_user_invert(int on);         /* stores the setting and repaints tc_screen() from the frame buffer. The host presents the result. */
int tc_output_inverted(void);
int tc_host_invert_load(void);           /* saved user setting 0/1, or -1 (weak default) for none. Asked once, in the first tc_run. */
void tc_host_invert_store(int on);
const uint8_t *tc_screen(void);
/* Save: a cache of tc_save_size() bytes (the board's allowance per program: 64 KB on the S3 profiles, 4 KB on the C3), loaded once in
 * tc_run. TC_SAVE_SIZE is the largest of them (the size of the buffers). A put changes the cache only; the image reaches the host
 * (tc_host_save_store) deferred, not on every put: when the program is left or replaced (exit, restart, another launch), when the
 * system menu opens, tc_save_flush(), and TC_SAVE_FLUSH_MS after the first put since the last write (the tc_advance clock). */
enum { TC_SAVE_SIZE = 65536 };
#ifndef TC_SAVE_FLUSH_MS                             /* A host that can lose a save to a power cut (a slide switch) defines a smaller value. */
#define TC_SAVE_FLUSH_MS 5000
#endif
int tc_save_size(void);
int tc_save_get(int off, void *dst, int len);
int tc_save_put(int off, const void *src, int len);
void tc_save_flush(void);
void tc_save_refused(void);              /* The host calls this between frames when its store has no room for a save. The old save is kept and the core shows a warning. */
void tc_host_save_load(uint8_t *buf, int len);
void tc_host_save_store(const uint8_t *buf, int len);
/* Random seed, asked once per tc_run. The weak default returns 0, which keeps hosts without the hook deterministic. */
uint64_t tc_host_entropy(void);
int64_t tc_host_unix_time(void);         /* seconds since 1970-01-01 UTC, or 0 when the host has no clock source (weak default) */
int tc_host_battery_mv(void);            /* millivolts at the cell (host applies the divider and ADC calibration), or -1 if unreadable (weak default) */
/* tc_host_parallel runs fn(ctx, 0..parts-1) and returns when all calls are done. The weak default runs the calls in turn (core/cols.h). */

/* Modeled frame cost on the target chip. OFF: no effect. SHOW: the host displays the cost. ENFORCE: frames are paced to the chip's speed. */
typedef struct {
    uint32_t lua_ops;          /* Lua VM price units. Host builds weight instructions by opcode class, firmware counts 1 per instruction. Pattern matching adds more. */
    uint32_t wasm_ops;
    uint32_t pixels;
    uint32_t present_bytes;
    uint32_t audio_samples;    /* channel-samples mixed: 1 per sounding synth voice or music track, 2 per sounding module channel */
    uint32_t audio_rendered;   /* samples rendered while anything sounded. Each frame is charged 22050/fps of these samples. */
    uint32_t modem_samples;
    uint32_t ccalls;
    uint32_t hostcalls;
} tc_chip_work;
extern tc_chip_work tc_chip_acc;
typedef struct {
    uint32_t total_us;                                           /* sum of the parts on the game core (audio_us is left out when audio has its own core) */
    uint32_t panel_us;
    uint32_t period_us;                                          /* frame time on the board: max(total_us, panel_us) if the transfer overlaps computing (DMA), their sum if the bus blocks the CPU */
    uint32_t lua_us, wasm_us, pixel_us, present_us, audio_us, modem_us;
    uint32_t ccall_us;
    uint32_t hostcall_us;
    uint32_t frame_us;                                           /* Fixed cost per frame, outside all work units. */
} tc_chip_cost;
enum { TC_CHIP_OFF, TC_CHIP_SHOW, TC_CHIP_ENFORCE };
enum { TC_CHIP_LUA, TC_CHIP_WASM, TC_CHIP_PIXEL, TC_CHIP_PRESENT, TC_CHIP_AUDIO, TC_CHIP_MODEM, TC_CHIP_FRAME, TC_CHIP_CCALL, TC_CHIP_HOSTCALL, TC_CHIP_KINDS };   /* TC_CHIP_FRAME: nanoseconds per frame, not per unit */
tc_chip_cost tc_chip_frame_cost(void);
tc_chip_work tc_chip_frame_counts(void);
uint32_t tc_chip_coeff_ns(int kind);
const char *tc_chip_profile(void);
int tc_chip_mode(void);
/* Returns 0 (counted), 1 (not counted) or 2 (not counted: emulator or interpreter). Uncounted programs run at host speed in ENFORCE mode. */
void tc_chip_machine_code(int on);               /* Set when the starting program is machine code on the board but runs on wasm3 on this host. Its operations are priced as machine code. */
int tc_chip_estimated(void);                     /* Returns 1 while the machine code price is used (the cost is an estimate). Always 0 on a chip without machine code. */
void tc_chip_unmetered(int kind);
int tc_chip_unmetered_kind(void);
void tc_chip_set_mode(int mode);                 /* Clamps mode to TC_CHIP_*, calls tc_host_chip_store and restarts the chip clock. */
void tc_chip_count_modem(uint32_t samples);      /* Called by the host with the number of 48 kHz samples passed to tc_shell_rx_push48. */
int tc_host_chip_load(void);                     /* Returns the saved mode, or -1 (weak default). Called once, at the first tc_run or tc_chip_mode. */
void tc_host_chip_store(int mode);

/* audio.c: 22050 Hz mono int16, 8 voices, integer math only.
 * sfx block, 12 bytes (multi-byte fields little-endian):
 *   [0]    wave: 0..3 square duty 12.5/25/50/75 %, 4 triangle, 5 saw, 6 noise, 7..10 wavetable slot 0..3
 *   [1]    volume 0..255
 *   [2,3]  start frequency, Hz (noise: LFSR clock rate), clamped to 16..11000
 *   [4,5]  pitch slide, int16 Hz per second
 *   [6]    attack  x 2 ms        0 -> full level
 *   [7]    decay   x 4 ms        full -> sustain
 *   [8]    sustain level 0..255 (of full)
 *   [9]    hold    x 10 ms       at sustain
 *   [10]   release x 4 ms        sustain -> 0, then the voice is free
 *   [11]   vibrato: high nibble depth in % of frequency, low nibble rate x 2 Hz (0 = off) */
enum { TC_SFX_BYTES = 12, TC_VOICES = 8, TC_SAMPLE_RATE = 22050, TC_PCM_RING = 1024 };
enum { TC_WAVE_SQ12, TC_WAVE_SQ25, TC_WAVE_SQ50, TC_WAVE_SQ75, TC_WAVE_TRI, TC_WAVE_SAW, TC_WAVE_NOISE,
       TC_WAVE_TAB0, TC_WAVE_TAB1, TC_WAVE_TAB2, TC_WAVE_TAB3, TC_WAVE_TABLES = 4 };
void tc_voice_stop(int voice);
void tc_wave_table(int slot, const uint8_t b[16]);   /* slot 0..3 = wave 7..10: 32 samples of 4 bits, high nibble first (Game Boy channel 3) */
int tc_sfx(const uint8_t p[TC_SFX_BYTES]);   /* Uses a free voice, else steals the oldest. Returns the voice index. */
int tc_tone(int freq_hz, int ms, int wave, int vol);
/* Note queue: delay_frames <= 0 plays at once, N >= 1 at the start of the Nth following update frame. Returns 0, or -1 if the queue is full. */
enum { TC_NOTE_QUEUE = 256 };
int tc_tone_at(int delay_frames, int freq_hz, int ms, int wave, int vol);
int tc_sfx_at(int delay_frames, const uint8_t p[TC_SFX_BYTES]);
void tc_snd_clear(void);                     /* Drops the pending notes. Sounding voices keep playing. */
/* Stream of int16 little-endian mono samples. tc_pcm_push takes the whole samples that fit in the ring and returns their count. */
int tc_pcm_push(const uint8_t *b, int len);
int tc_pcm_free(void);
int tc_pcm_square(int hz, int ms, int vol, int duty);   /* Queues a square wave (hz 0 = silence, vol 0..255, duty 1..99 % high). The phase carries over. Returns the number of samples that fit. */
int tc_pcm_drain(int16_t *out, int max);       /* For a host without a mixer. Returns the number of samples taken from the ring. */
uint32_t tc_pcm_underruns(void);
void tc_audio_render(int16_t *out, int n);
void tc_audio_reset(void);
int tc_audio_peak(void);                     /* max |sample| rendered since the previous call */

/* Music times are in audio samples. Tracks are 0-based, with one voice per track. A module (MOD/XM/S3M, ibxm in third_party/) and a synth song replace each other. Return value: 0 = ok, -1 = error (tc_music_error). */
enum { TC_MUSIC_TRACKS = 16 };
#ifndef TC_MUSIC_INST
#define TC_MUSIC_INST 255                    /* Instrument slots, 12 bytes each. 255 is the largest value of the u8 inst byte of an event (0 = the track's own slot). */
#endif
/* Music memory counts against the program's memory budget. */
#ifndef TC_MUS_HEAP
#define TC_MUS_HEAP 1
#endif
int tc_music_begin(int tempo, int loop);     /* Stops the music and starts a new song. tempo is in quarter notes per minute (MML default 120). */
int tc_music_inst(int slot, const uint8_t b[TC_SFX_BYTES]);   /* Instrument slot 0..TC_MUSIC_INST-1 takes an sfx block. Slot n is the instrument of track n. */
int tc_music_mml(int track, const char *s, int len);
/* The slot plays shared instrument NAME (no "@") at vol 0..255. The host must not hold its audio lock. A synth voice replaces a missing instrument (warning). */
#define TC_INSTRUMENT_NAME 20
#define TC_MUSIC_SAMPLED 32
int tc_music_sample(int slot, const char *name, int len, int vol);
int tc_music_note(int track, int at, int hz, int dur, int vol, int inst);   /* at and dur are in samples, vol is 0..255. inst 0 is the track's own slot, other values select slot 1..TC_MUSIC_INST. */
int tc_music_reg(int track, int at, int hz, int vol, int inst);   /* Sets pitch and volume of the track's voice at `at`. Starts the voice if it is silent or if inst differs from the sounding one. hz 0 releases. */
uint32_t tc_music_peak(void);
int tc_music_stream(const uint8_t *b, int len);              /* 8-byte records played beside the events. The copy uses the program's memory budget until the song's memory is freed. -1 when there is no room. */
int tc_music_wave(int track, int at, int wave);              /* wave: 0..10 */
int tc_music_loop_at(int at);                /* Loop point in samples (default 0). The song ends at its last event or rest. */
int tc_music_go(void);
int tc_music_play(const char *s, int len, int loop);
int tc_music_module(const uint8_t *b, int len, int loop);     /* Takes a MOD, XM or S3M file. The bytes are decoded into a copy, and the caller's buffer is not kept. */
/* Shared instrument as XM bytes in the scratch window, valid until the next use of the window. Returns 0, -1 (no such name) or -2 (cannot be read) */
int tc_instrument_read(const char *name, const uint8_t **p, uint32_t *len);
void tc_music_stop(int fade_ms);
void tc_music_mute(int track, int on);       /* track: synth track or module channel. Muting a synth track cuts its sounding notes */
void tc_music_vol(int track, int vol256);    /* vol256: 0..256. Track -1 is the whole music */
void tc_music_tempo(int bpm);                /* Synth: sets the song speed so that the first tempo equals bpm. Module: bpm is the tempo, 32..255 */
int tc_music_pos(void);                      /* Position in ms in the current pass, as heard (output latency subtracted). Just after a loop, the position is at the end of the previous pass */
int tc_host_audio_latency_ms(void);          /* host: ms from a rendered sample to the speaker (output buffers and driver). Weak default 0 */
void tc_host_audio_lock(void);              /* host: lock held by the output task while it renders. Weak defaults do nothing */
void tc_host_audio_unlock(void);
/* Short tune over the song. tc_music_stop lets the tune finish, a new song ends it. tc_music_playing returns 1 while the tune sounds */
enum { TC_JINGLE_START, TC_JINGLE_WIN, TC_JINGLE_LOSE, TC_JINGLE_LEVEL, TC_JINGLE_PICKUP, TC_JINGLES };
void tc_music_jingle(int tune);
int tc_music_playing(void);
int tc_music_pause(int on);                  /* on: the music is silent and keeps its position. Returns 1 if paused, 0 if no music plays. tc_music_stop and new music end the pause */
int tc_music_error(uint8_t *o, int o_len);   /* Copies the last error text to o, NUL padded, and returns 0. After a successful call, the text is a warning ("warning: ...") or empty */
int tc_music_song(void);                     /* Serial number of the song that tc_music_go started last, 0 = none */
int tc_music_tracks(void);
int tc_music_length_ms(void);
int tc_music_track_range(int track, int *lo_hz, int *hi_hz);

/* run_lua.c / run_wasm.c: run a guest program through the same API (tools/api.def).
 * Lua: global functions init() update() draw(); the source is text, not bytecode.
 * WASM: exports init, update, draw; imports come from module "env". The bytes must stay valid
 * while the program runs. Both: return 0 and register the program with tc_run, or return -1 with the
 * message in tc_run_error() (core/run.h) and an error screen registered instead. A fault during
 * update/draw shows the same error screen and stops the program. tc_run_wasm(NULL, 0) starts the machine code the launch staged (core/aot.h) and
 * returns 1, with nothing started, when the host does not run it: the launcher then unpacks the module and calls tc_run_wasm again. */
int tc_run_lua(const char *src, uint32_t len);
int tc_run_wasm(const uint8_t *bin, uint32_t len);
extern uint32_t tc_lua_mem_cap;          /* Lua heap limit in bytes, set by tc_board_set. Set the limit before tc_run_lua */

/* Gives data to the WASM program (cart_buffer, cart_start). NULL body: ranged cart. Returns 0, a refusal code of cart_start (>0) or TC_DATA_* */
enum { TC_DATA_NO_EXPORTS = -1, TC_DATA_TOO_BIG = -2, TC_DATA_BAD_OFFSET = -3, TC_DATA_TRAP = -4 };
int tc_run_wasm_data(const uint8_t *body, uint32_t len);
/* tc_run_wasm_data for a user's file without a program header. cart_file gets kind, the index of the file extension in `opens` (0 = accepted) */
int tc_run_wasm_file(const uint8_t *body, uint32_t len, int kind);

/* Runs a cartridge file (docs/cart.md). Returns 0 or TC_LAUNCH_*. On failure, tc_run_error() gives the reason and an error screen is registered */
enum { TC_LAUNCH_BAD_CART = -1, TC_LAUNCH_NO_ROOM = -2, TC_LAUNCH_NO_PROGRAM = -3, TC_LAUNCH_NOT_A_PROGRAM = -4,
       TC_LAUNCH_START_FAILED = -5, TC_LAUNCH_DATA_REFUSED = -6, TC_LAUNCH_NO_SCREEN = -7, TC_LAUNCH_NO_MEMORY = -8, TC_LAUNCH_NO_RUNTIME = -9 };
int tc_cart_launch(const uint8_t *buf, uint32_t len);

/* Runs the host's shell cart (id "launcher", the only cart with sys_* calls). buf must stay valid while the shell runs */
int tc_run_shell(const uint8_t *buf, uint32_t len);

#endif
