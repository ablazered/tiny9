#include "host.h"
static int bad; static void is(const char *n, int ok) { printf("%s: %s\n", n, ok ? "ok" : "BAD"); bad += !ok; }
static void spoil(int at) { FILE *f = fopen(getenv("SAVE"), "r+b"); fseek(f, at, SEEK_SET); const int c = fgetc(f); fseek(f, at, SEEK_SET); fputc(c ^ 0x5a, f); fclose(f); }
int main(void) {
    remove(getenv("SAVE")); init(); while (!ready) update(); is("empty save: no career", !cr.begun);
    save.magic = SAVED4; save.best[3] = 4321; save_put(0, &save, sizeof save); cr = (Career){0}; cr_load(); is("a save from before the career: none, laps kept", !cr.begun && (save_get(0, &save, sizeof save), save.best[3] == 4321));
    cr = (Career){.begun = 1, .money = 700}; cr_save(); cr.money = 900; cr_save(); cr = (Career){0}; cr_load(); is("the newer copy is read", cr.money == 900);
    spoil(CR_AT + (int)(cr.seq & 1) * CR_STEP + 9); cr_load(); is("the newer one spoilt: the older is read", cr.begun && cr.money == 700); cr_save(); cr.money = 0; cr_load(); is("and it goes on from there", cr.money == 700);
    spoil(CR_AT + 9); spoil(CR_AT + CR_STEP + 9); cr_load(); is("both spoilt: a new career, no crash", !cr.begun); save_get(0, &save, sizeof save); is("the laps of the quick race are still there", save.best[3] == 4321);
    cr = (Career){.begun = 1, .money = 5}; cr_save(); career_enter(); scr = S_AGAIN; Keys k = {.start = 1}; career_menu(&k); is("A keeps the career", cr.money == 5 && scr == S_HOME); scr = S_AGAIN; k = (Keys){.no = 1}; career_menu(&k); is("B keeps it", cr.money == 5); scr = S_AGAIN; k = (Keys){.up_x = 1}; career_menu(&k); is("X loses it", !cr.begun && scr == S_PICK); cr_load(); is("and that is written down", !cr.begun);
    cr = (Career){.begun = 1, .money = 0}; career_home(); career_go(STREET_RACE); is("without money a race can be begun", want_race); puts(bad ? "BAD" : "all ok"); return bad;
}
