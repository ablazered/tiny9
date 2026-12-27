/* Separate test program: the host's saved settings are read only once, in the first tc_run of the process. */
#include <stdio.h>
#include <string.h>
#include "tc.h"

int tc_host_setting_load(const char *key, int max) {
    (void)max;
    return !strcmp(key, "music") ? 3 : !strcmp(key, "sfx") ? 11 : !strcmp(key, "hints") ? 0 : !strcmp(key, "lang") ? 7 : -1;   /* lang: 7 is French; a value past the list (the host passes max = the last index) is not taken */
}
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }
static const tc_program prog = { NULL, NULL, NULL };

int main(void) {
    tc_run(&prog);
    int ok = tc_music_volume() == 3 && tc_sfx_volume() == 10 && tc_difficulty_count() == 0 && tc_hints_enabled() == 0 && tc_lang() == TC_LANG_FR;
    tc_set_music_volume(7);
    tc_run(&prog);
    ok = ok && tc_music_volume() == 7;
    printf(ok ? "settings load ok\n" : "settings load FAILED\n");
    return ok ? 0 : 1;
}
