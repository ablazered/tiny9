/* Host test of the career with a real save. Usage: career W H [CUT]. With CUT, the test powers off during race number CUT and restarts. */
#define main_c "auto.c"
#include "host.h"
int main(int c, char **a) {
    BW = atoi(a[1]); BH = atoi(a[2]); const int cut = c > 3 ? atoi(a[3]) : 0; init_(); int last = -1, n = 0; for (int i = 0; i < 900000 && !done_; i++) { update_(); const int s = mode * 1000 + (mode == CAREER_ ? scr * 100 + cur : mode == DONE ? (mt >= 60) * 10 : 0); static int age; age = s == last ? age + 1 : 0; last = s; if (age == 20 && ready && mode != RACE && mode != COUNT && n < 400) { draw(); char f[60]; sprintf(f, "build/cr-%03d.pgm", n++); pgm(f); }
        if (cut && races_ == cut && mode == RACE && race_t == 900) { printf("CUT with %d $, rung %d, %d parts\n", cr.money, cr.rung, cr_parts(cr.p)); return 0; } }
    printf("races %d, money %d, rung %d, parts %d %d %d %d, screens %d\n", races_, cr.money, cr.rung, cr.p[0], cr.p[1], cr.p[2], cr.p[3], n); return 0;
}
