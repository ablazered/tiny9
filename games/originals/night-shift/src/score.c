enum { SECT = 4, NGHOST = 556, GSTEP = 6 };
typedef struct { u16 s; s8 o, a; } Mark;            /* s: 1/16 m along the track. o: 1/10 m to the side. a: angle to the track direction in 1/256 turns. */
typedef struct { int magic, slot, cs, n, sect[SECT]; Mark m[NGHOST]; } Ghost;
static Ghost ghost, lap_now;
static int crossed[NRACE][LAPS_MAX * SECT];         /* Time at which each car reaches the end of each quarter lap, in 1/100 s (0: not reached). */
static struct { int bends, clean, late, slide; float drift; int no, spoilt; float over; } score;
static void score_new(void) { memset(crossed, 0, sizeof crossed); memset(&score, 0, sizeof score); score.no = -1; lap_now.n = 0; }
static char gap_text[24];
static const char *signed_cs(int cs) { static char b[12]; char *p = b; const int v = imin(9999, cs < 0 ? -cs : cs); *p++ = cs < 0 ? '-' : '+'; for (const char *q = num(v / 100); *q;) *p++ = *q++; *p++ = '.'; *p++ = (char)('0' + v / 10 % 10); *p++ = (char)('0' + v % 10); *p = 0; return b; }
static void gap_say(int cs, const char *who) { char *p = gap_text; for (const char *q = signed_cs(cs); *q;) *p++ = *q++; if (who) { *p++ = ' '; while (*who && p < gap_text + 22) *p++ = *who++; } *p = 0; say(gap_text); }
static void score_step(int lap_cs) {
    const Car *c = &K[0]; const int cs = race_t * 10 / 3;
    if (nr == 1) {
        if (lap_cs >= 0 && race_t % GSTEP == 0 && lap_now.n < NGHOST) { const float a = (c->h + c->slip) * 40.744f; lap_now.m[lap_now.n++] = (Mark){(u16)(int)(c->s * 16), (s8)clampf(c->o * 10, -127, 127), (s8)clampf(a, -127, 127)}; }
        const int q = (int)(c->s / (LAPM / SECT)); if (lap_cs > 100 && c->lap >= 0 && c->dist > 0 && q > 0 && q < SECT && !lap_now.sect[q - 1]) { lap_now.sect[q - 1] = lap_cs; if (ghost.cs) gap_say(lap_cs - ghost.sect[q - 1], 0); }
    } else for (int i = 0; i < nr; i++) {
        const int q = K[i].dist > 0 ? (int)(K[i].dist / (LAPM / SECT)) : 0; if (q < 1 || q > LAPS * SECT || crossed[i][q - 1]) continue; crossed[i][q - 1] = cs; if (mode != RACE) continue;
        int ahead = 0, who = 0; for (int j = 0; j < nr; j++) if (j != i && crossed[j][q - 1]) { ahead++; if (crossed[j][q - 1] >= crossed[who == i ? j : who][q - 1] || !crossed[who][q - 1] || who == i) who = j; }
        if (!i && ahead) gap_say(cs - crossed[who][q - 1], name_[who]); else if (i && ahead == 1 && who == 0) gap_say(crossed[0][q - 1] - cs, name_[i]);
    }
    if (mode != RACE) return;
    const int no = bend_no[(int)(c->s / STEP) % NN]; if (ev_hit || ev_scrape) score.spoilt = 1; score.over = fmax1(score.over, c->v - at_line(drv[0].top, c->s));
    if (no != score.no) { if (score.no >= 0) { score.bends++; if (!score.spoilt) { score.clean++; if (score.over > 2) { score.late++; style += 60; if (!note_t) say("LATE BRAKE"); } } } score.no = no; score.spoilt = 0; score.over = 0; }
    if (fabs1(c->slip) > 0.26f && c->v > 9) { score.drift += c->v * DT; score.slide = imax(score.slide, (int)(fabs1(c->slip) * 57.3f)); }
}
static void lap_begin(void) { lap_now.n = 0; for (int i = 0; i < SECT; i++) lap_now.sect[i] = 0; }
static int lap_end(int cs) { if (ghost.cs && cs >= ghost.cs) return 0; if (lap_now.n < 20 || lap_now.n >= NGHOST) return 0; lap_now.cs = cs; lap_now.sect[SECT - 1] = cs; lap_now.slot = SLOT; ghost = lap_now; return 1; }
static int ghost_at(int cs, float *s, float *o, float *a) {
    const float t = (float)cs * 0.3f / GSTEP; const int i = (int)t; if (!ghost.cs || cs < 0 || i + 1 >= ghost.n) return 0; const Mark *p = &ghost.m[i], *q = p + 1; const float f = t - (float)i; float d = (float)(q->s - p->s) / 16; if (d < -LAPM / 2) d += LAPM; if (fabs1(d) > 20) d = 0;
    *s = way((float)p->s / 16 + d * f); *o = ((float)p->o + (float)(q->o - p->o) * f) * 0.1f; *a = ((float)p->a + (float)(q->a - p->a) * f) / 256; return 1;
}
static int medal(int cs, int lap) { const short *T = MEDALS[level][tune][SLOT_WAY][lap]; for (int i = 0; i < 3; i++) if (cs && cs <= T[i] * 10) return i + 1; return 0; }
