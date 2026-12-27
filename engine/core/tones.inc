#ifdef TC_TRUE_TONES
static uint8_t over_plane[TC_BOARD_MAX_SCREEN];
static uint32_t tone_of_px[TC_BOARD_MAX_SCREEN * 8], tone_frame[TC_BOARD_MAX_SCREEN * 8];
static uint8_t chrome_twin[TC_BOARD_MAX_SCREEN];

void tc_tones_begin(void) { if (tc.over) memset(over_plane, 0xFF, sizeof over_plane); }
int tc_tones(void) { return tones_on; }
static int tones_asked, tones_debug;
void tc_tones_debug(int on) { tones_debug = on != 0; }
int tc_tones_ask(void) { tones_asked = 1; return tones_on; }
int tc_tones_offered(void) { return tones_debug && (tc_pic_used() || tones_asked) && tc_colors_available(); }
static void tones_apply(int on) {
    const int screen_now = tc.fbp == tc.fb;
    tones_on = on;
    tc.over = saved.over = on ? over_plane : NULL;
    if (screen_now) tc.maskp = tc.over;
    if (!saved.fbp || saved.fbp == saved.fb) saved.maskp = tc.over;
    tc_modes(tc.dither, tc.drawmode);
    saved.plain = saved.dither >= 16 && saved.drawmode == TC_DRAW_INK && !saved.maskp && !saved.gp;
    tc_tones_begin();
}
void tc_tones_load(void) { tones_asked = 0; tones_apply(tones_debug && tc_colors_available() && tc_host_setting_load("tones", 1) == 1); }
void tc_tones_set(int on) { if (!tones_debug || !tc_colors_available() || (on != 0) == tones_on) return; tones_apply(on != 0); tc_host_setting_store("tones", tones_on); }
void tc_tone_px(int x, int y, uint32_t rgb) {
    tone_of_px[(size_t)y * (size_t)tc.stride * 8 + (size_t)x] = 0xFF000000u | (rgb & 0xFF) << 16 | (rgb & 0xFF00) | (rgb >> 16 & 0xFF);
    over_plane[(size_t)y * (size_t)tc.stride + (size_t)(x >> 3)] &= (uint8_t)~(0x80u >> (x & 7));
}
/* The core's overlay is also drawn over the complement of the frame. Pixels that are alike in both results belong to the overlay. */
static void tones_present(uint8_t flip) {
    const int n = tc_phys_bytes(), pw = tc_phys_w(), ps = tc_phys_stride(), s = tc.scale, ox = (pw - tc.w * s) / 2, oy = (tc_game_h() - tc.h * s) / 2;
    for (int i = 0; i < n; i++) chrome_twin[i] = (uint8_t)~screen[i];
    chrome_paint(screen, flip);
    chrome_paint(chrome_twin, flip);
    memset(tone_frame, 0, sizeof tone_frame);
    for (int y = 0; y < tc.h * s; y++) for (int x = 0; x < tc.w * s; x++) {
        const int lx = x / s, ly = y / s, X = ox + x, Y = oy + y, k = Y * ps + (X >> 3), m = 0x80 >> (X & 7);
        if (over_plane[ly * tc.stride + (lx >> 3)] & 0x80 >> (lx & 7) || !((screen[k] ^ chrome_twin[k]) & m)) continue;
        const uint32_t c = tone_of_px[ly * tc.stride * 8 + lx];
        tone_frame[Y * pw + X] = flip ? c ^ 0x00FFFFFFu : c;
    }
    tones_shown = 1;
}
const uint32_t *tc_tones_frame(void) { return tones_on && tones_shown && !menu_open && kbd_state != KBD_OPEN ? tone_frame : NULL; }
static const char *tones_label(void) {
    static const char *const T[TC_LANGS] = { [TC_LANG_EN] = "Real colors", [TC_LANG_RU] = "Настоящие цвета", [TC_LANG_UK] = "Справжні кольори", [TC_LANG_ZH] = "真实颜色", [TC_LANG_ES] = "Colores reales", [TC_LANG_PT] = "Cores reais", [TC_LANG_DE] = "Echte Farben", [TC_LANG_FR] = "Vraies couleurs", [TC_LANG_JA] = "リアルカラー" };
    return T[lang];
}
#endif
