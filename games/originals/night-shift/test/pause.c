#include "host.h"
static int bad, shots; static void ok(int v, const char *what, const char *where) { if (!v) { bad++; printf("WRONG %s: %s\n", where, what); } }
static void push(int b) { pressed = held = 1 << b; update(); pressed = held = 0; } static void run(int n) { while (n--) update(); }
static void shoot(void) { char s[60]; draw(); sprintf(s, "build/pa-%d-%d.pgm", W, shots++); pgm(s); }
static void quick_(int alone) { career_on = career = 0; nr = alone ? 1 : NRACE; way_no = 0; menu = QUICK_; race_new(); go_mode(COUNT); }
static void enter(int how) { cr = (Career){.begun = 1, .model = 1, .rung = 1, .races = 3, .money = 700, .p = {1, 1, 0, 0}}; if (how < 2) { quick_(how); return; } if (!career_on) career_enter(); scr = S_HOME; career_go(how == 2 ? STREET_RACE : DUEL); for (int i = 0; i < 999 && want_race; i++) update(); }
int main(int c, char **a) {
    (void)c; BW = atoi(a[1]); BH = atoi(a[2]); init(); while (!ready) update(); shot.on = 0; go_mode(TITLE); while (!prep_step(1)) { }
    static const char *const HOW[4] = {"QUICK RACE", "ALONE", "STREET RACE", "DUEL"}, *const AT[4] = {"count", "race", "finish", "results"};
    for (int how = 0; how < 4; how++) for (int at = 0; at < 4; at++) for (int leave = 0; leave < 4; leave++) {
        if (how == 1 && at > 1) continue; enter(how); char w[60]; sprintf(w, "%s, %s", HOW[how], AT[at]); run(50); ok(mode == COUNT, "no count", w); if (at) { run(200); ok(mode == RACE, "no race", w); }
        if (at > 1) { K[0].dist = finish() + 1; K[0].lap = LAPS; update(); ok(mode == DONE, "no finish", w); run(at == 2 ? 20 : 100); }
        if (!leave) draw(); const Career was = cr; const int m = mode, t = mt, r = race_t, car_ = tune; const Car me = K[0]; push(BTN_START); ok(paused && music_stands && mode == m, "START is no pause", w); if (!leave) shoot(); run(90); ok(mt == t && race_t == r && !memcmp(&me, &K[0], sizeof me), "the race goes on", w);
        if (leave < 3) { push(leave == 0 ? BTN_START : leave == 1 ? BTN_B : BTN_A); ok(!paused && !music_stands && mode == m && mt == t && race_t == r, "it does not go on", w); update(); ok(mt == t + 1, "it stands still", w); }
        else { push(BTN_DOWN); ok(paused && mode == m, "DOWN leaves", w); if (at < 2) shoot(); push(BTN_A); ok(!paused && !music_stands && mode == (how < 2 ? TITLE : CAREER_), "it is not left", w); }
        ok(!memcmp(&was, &cr, sizeof cr) && car_ == tune, "the career or the car is changed", w);
    }
    for (int how = 0; how < 4; how++) for (int b = 0; b < 10; b++) { if (b == BTN_START) continue; enter(how); run(300); const Career was = cr; const int car_ = tune; push(b); run(3); push(b); run(3); ok(mode == RACE && !paused && car_ == tune && !memcmp(&was, &cr, sizeof cr), "another button does something", HOW[how]); }
    for (int b = BTN_A; b <= BTN_SELECT; b++) { if (b == BTN_START) continue; enter(2); run(300); K[0].dist = finish() + 1; K[0].lap = LAPS; update(); for (int i = 0; i < 9; i++) { push(b); run(6); } ok(mode == DONE, "a button leaves the results before they can be read", "STREET RACE"); }
    printf("pause: %d wrong\n", bad); return bad != 0;
}
