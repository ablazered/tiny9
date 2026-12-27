__attribute__((weak)) int tc_host_backlight_steps(void) { return 0; }
__attribute__((weak)) void tc_host_backlight_set(int level) { (void)level; }

static int bl_level, bl_loaded, bl_dimmed, bl_started;
static uint32_t bl_presses, bl_active_ms;

static int bl_steps(void) {
    const int n = tc_host_backlight_steps();
    return n < 0 ? 0 : n > TC_BACKLIGHT_STEPS_MAX ? TC_BACKLIGHT_STEPS_MAX : n;
}

static void bl_load(int n) {
    if (bl_loaded || !n) return;
    bl_loaded = 1;
    const int v = tc_host_setting_load("backlight", n - 1);
    bl_level = v >= 0 && v < n ? v : n - 1;
    tc_host_backlight_set(bl_level);
}

int tc_backlight(void) {
    const int n = bl_steps();
    bl_load(n);
    return !n ? 0 : bl_level < n ? bl_level : n - 1;
}

void tc_set_backlight(int level) {
    const int n = bl_steps();
    if (!n) return;
    bl_load(n);
    bl_level = level < 0 ? 0 : level >= n ? n - 1 : level;
    tc_host_setting_store("backlight", bl_level);
    if (!bl_dimmed) tc_host_backlight_set(bl_level);
}

int tc_backlight_dimmed(void) { return bl_dimmed; }

/* Call before any code reads the buttons. A return of 1 means that this press woke the backlight and the caller must hide the press. */
static int backlight_poll(uint32_t now_ms) {
    const int n = bl_steps();
    if (!n) return 0;
    bl_load(n);
    const uint32_t p = tc_input_presses();
    const int pressed = p != bl_presses;
    bl_presses = p;
    if (!bl_started || pressed || tc_input_any_down()) {
        bl_started = 1;
        bl_active_ms = now_ms;
    }
    if (bl_dimmed && pressed) {
        bl_dimmed = 0;
        tc_host_backlight_set(tc_backlight());
        return 1;
    }
    if (!bl_dimmed && now_ms - bl_active_ms >= TC_BACKLIGHT_IDLE_MS) {
        bl_dimmed = 1;
        tc_host_backlight_set(0);
    }
    return 0;
}
