#include "run.h"
#include "help.h"
#include "tc_state.h"
#include <string.h>

static char error_text[400];
static char program_id[64];
static int has_error;

void tc_run_fail(const char *runtime, const char *msg) {
    if (has_error) return;
    has_error = 1;
    tc_audio_reset();
    size_t i = 0;
    if (*runtime) {
        for (const char *p = runtime; *p && i < sizeof error_text - 2; p++) error_text[i++] = *p;
        if (i < sizeof error_text - 2) error_text[i++] = ':';
        if (i < sizeof error_text - 2) error_text[i++] = ' ';
    }
    const char *m = msg ? msg : "?";
    int n = (int)strlen(m), room = (int)(sizeof error_text - 1 - i);
    if (n > room) n = tc_utf8_cut(m, room);
    for (int k = 0; k < n; k++) error_text[i++] = m[k] == '\t' ? ' ' : m[k];   /* the font has no tab */
    error_text[i] = 0;
}

static int start_w, start_h;
void tc_run_start_screen(int w, int h) { start_w = w; start_h = h; }

void tc_run_apply_start_screen(void) {
    if (start_w && !tc_set_screen(start_w, start_h)) return;
    tc_set_screen(tc_phys_w(), tc_phys_h() - tc_hints_zone_logical());
}

const char *tc_run_error(void) { return has_error ? error_text : NULL; }
void tc_run_clear_error(void) { has_error = 0; error_text[0] = 0; }

void tc_run_draw_error(void) {
    tc_surface_end();
    tc_modes(16, TC_DRAW_INK);
    tc.text_step = tc.icons = 0;
    tc_font(0);
    tc_cls(0);
    tc_color(1);
    tc_textbox(error_text, (int)strlen(error_text), 2, 4, tc_width() - 4, 0, 1);
    const char *back = tc_back_text();
    tc_text(back, 2, tc_height() - tc_font_h() - 2);
}

void tc_run_error_update(void) {
    if (tc_btnp(0xFF)) tc_request_exit();
}

static const tc_program error_program = { NULL, tc_run_error_update, tc_run_draw_error };

int tc_run_abort(const char *runtime, const char *msg) {
    tc_run_fail(runtime, msg);
    tc_help_stage(NULL);
    tc_help_begin(NULL, 0);
    tc_run(&error_program);
    return -1;
}

void tc_api_blit(const uint8_t *bits, int w, int h, int x, int y, int flags) {
    tc_sprite s = { (uint16_t)w, (uint16_t)h, bits, NULL };
    tc_blit(&s, x, y, flags);
}

static char last_id[64];

void tc_set_program_id(const char *id) {
    tc_save_flush();                     /* Write a pending save before the id changes: the save belongs to the old program. */
    if (id && !strcmp(id, "launcher")) {
        if (strcmp(program_id, "launcher")) memcpy(last_id, program_id, sizeof last_id);
        else last_id[0] = 0;
    }
    size_t i = 0;
    for (; id && id[i] && i < sizeof program_id - 1; i++) program_id[i] = id[i];
    program_id[i] = 0;
}

const char *tc_sys_last(void) { return last_id[0] ? last_id : NULL; }

const char *tc_program_id(void) { return program_id; }
