enum { MENU_OFF_HOLD_MS = 1500, CHORD_CAPTION_S = 1, CHORD_TEXT = 48, VOLUME_CELLS = 10, CHORD_UNMUTE_DEFAULT = 5 };

enum { CHORD_ACTIONS = TC_BTN_LEFT | TC_BTN_RIGHT | TC_BTN_UP | TC_BTN_DOWN | TC_BTN_B | TC_BTN_X | TC_BTN_Y };

static char chord_text[CHORD_TEXT];
static TC_STATE int chord_bar = -1;
static TC_STATE int chord_cells = VOLUME_CELLS;
static uint32_t chord_until;
static TC_STATE int unmute_volume = CHORD_UNMUTE_DEFAULT;

static void chord_run_start(void) {
    chord_until = 0;
    tc_input_chord_reset();
}

static void chord_say(const char *a, const char *b, const char *c, int bar) {
    int n = 0;
    const char *part[3] = { a, b, c };
    for (int i = 0; i < 3; i++)
        for (const char *p = part[i]; p && *p && n < CHORD_TEXT - 1; p++) chord_text[n++] = *p;
    chord_text[n] = 0;
    if (n == CHORD_TEXT - 1) chord_text[tc_utf8_cut(chord_text, n)] = 0;
    chord_bar = bar;
    chord_cells = VOLUME_CELLS;
    chord_until = frame_no + (uint32_t)(CHORD_CAPTION_S * fps);
}

static void chord_on_off(int label, int on, int bar) {
    const int big = tc_phys_w() >= 320;
    chord_say(tr(label, big), tr(S_COLON, big), tr(on ? S_ON : S_OFF, big), bar);
}

static void chord_act(uint32_t b) {
    const int big = tc_phys_w() >= 320;
    if (b & (TC_BTN_UP | TC_BTN_DOWN)) {
        tc_set_volume(volume + (b & TC_BTN_UP ? 1 : -1));
        if (volume > 0) unmute_volume = volume;
        chord_say(tr(S_VOLUME, big), "", "", volume);
    } else if (b & TC_BTN_B) {
        if (volume > 0) { unmute_volume = volume; tc_set_volume(0); }
        else tc_set_volume(unmute_volume);
        chord_on_off(S_CH_SOUND, volume > 0, -1);
    } else if (b & TC_BTN_X) {
        invert_set_user(!user_invert);
        chord_on_off(S_INVERT, user_invert, -1);
    } else if (b & TC_BTN_Y) {
        const int n = bl_steps();
        if (!n) return;
        tc_set_backlight((tc_backlight() + 1) % n);
        chord_say(tr(S_BACKLIGHT, big), "", "", tc_backlight() + 1);
        chord_cells = n;
    } else if (!tc_pic_used()) {
        chord_say(tr(S_CH_NO_PICTURE, big), "", "", -1);
    } else {
        tc_pic_mode_step(b & TC_BTN_RIGHT ? 1 : -1);
        chord_say(tr(S_CH_PICTURE, big), tr(S_COLON, big), tc_pic_mode_name(tc_pic_mode(), tc_phys_w() >= 320), -1);
    }
}

static void chords_poll(uint32_t now_ms) {
    const uint32_t act = tc_input_chord_take(now_ms);
    for (uint32_t b = TC_BTN_LEFT; b <= TC_BTN_Y; b <<= 1)
        if (act & b & CHORD_ACTIONS) chord_act(b);
    if (tc_input_menu_ms(now_ms) >= MENU_OFF_HOLD_MS && tc_host_can_hibernate()) {
        tc_input_menu_cancel();
        tc_hibernate_request();
    }
}

static void chord_paint(uint8_t *phys, uint8_t flip) {
    if (frame_no >= chord_until || !chord_text[0]) return;
    const int bar_w = chord_bar >= 0 ? 4 * chord_cells + 3 : 0, pw = tc_phys_w();
    char text[CHORD_TEXT];
    memcpy(text, chord_text, sizeof text);
    const int old = tc.font;
    tc.font = 0;
    for (int n = (int)slen(text); n > 0 && tc_text_width(text) + 6 + bar_w > pw; ) text[n = tc_utf8_cut(text, n - 1)] = 0;
    const int tw = tc_text_width(text), w = tw + 6 + bar_w;
    tc.font = old;
    const int h = HINT_H + 1;          /* One row taller than the hint box, so that the descenders of the 6x10 font end a row above the border. */
    pen_t pen;
    pen_begin(&pen, w, h);
    tc_color(1);
    tc_rect(0, 0, w, h);
    tc_text(text, 3, 1);
    for (int i = 0; chord_bar >= 0 && i < chord_cells; i++) {
        if (i < chord_bar) tc_rectfill(3 + tw + 3 + 4 * i, 2, 3, HINT_H - 4);
        else tc_rect(3 + tw + 3 + 4 * i, 2, 3, HINT_H - 4);
    }
    pen_end(&pen);
    rows_to_phys(phys, flip, (pw - w) / 2, 0, w, h);
}
