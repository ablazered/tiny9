typedef struct { u32 magic, seq; int money; short best[8]; u16 races; u8 begun, model, p[PARTS], kit, neon, rung, medals[HALF], tried; u32 sum; } Career;       /* kit: 1 is the SPORT body, 2 is the SUPERCAR body. medals: each entry holds race i and race i + HALF, three bits for each race. */
static Career cr; static int cr_best[8]; enum { CR_MAGIC = 0x4e534331, CR_AT = 400, CR_STEP = 56 };        /* The save has two copies, written in turn. If one copy is damaged, the other copy is one save older. */
_Static_assert(sizeof(Career) <= CR_STEP && CR_AT + 2 * CR_STEP <= 512, "the ghosts begin at 512");
static u32 sum_of(const void *c, int n) { u32 h = 2166136261u; const u8 *p = c; for (int i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u; return h; }
static u32 cr_sum(const Career *c) { return sum_of(c, (int)__builtin_offsetof(Career, sum)); }
static int cr_good(const Career *c) { if (c->magic != CR_MAGIC || c->sum != cr_sum(c) || c->model >= NTUNE || c->rung > RIVALS || c->kit > 2 || c->money < 0) return 0; for (int i = 0; i < PARTS; i++) if (c->p[i] > GRADES) return 0; return 1; }
static int cr_read(int i, Career *c) { return save_get(CR_AT + i * CR_STEP, c, (int)sizeof *c) == 0 && cr_good(c); }
static void cr_load(void) { Career a[2]; int ok[2]; for (int i = 0; i < 2; i++) ok[i] = cr_read(i, &a[i]); if (!ok[0] && !ok[1]) { cr = (Career){0}; return; } cr = a[!ok[0] || (ok[1] && a[1].seq > a[0].seq)]; }
static void cr_save(void) { for (int i = 0; i < 8; i++) cr.best[i] = (short)(cr_best[i] / 10); cr.magic = CR_MAGIC; cr.seq++; cr.sum = cr_sum(&cr); save_put(CR_AT + (int)(cr.seq & 1) * CR_STEP, &cr, (int)sizeof cr); }
enum { S_PICK, S_HOME, S_GARAGE, S_RIVAL, S_AGAIN }; enum { STREET_RACE = 1, DUEL };
static int scr, cur, event_, want_race, said_t; static const char *said; static struct { int way_no, way_back, tune, level, nr; } quick;
static struct { int place, medal, pay_place, pay_medal, pay_clean, extra, total, won; } res; static short spent[2][2];      /* spent: step counts of the player and the rival in bends (braking included) and on straights. */
static int cr_parts(const u8 *p) { int n = 0; for (int i = 0; i < PARTS; i++) n += p[i]; return n; }
static void looks(u8 *l) {
    l[0] = l[1] = l[2] = (u8)level; if (!career_on) return; l[0] = l[1] = l[2] = (u8)(career == STREET_RACE ? event_ >= HALF ? event_ > HALF ? 2 : 1 : 0 : 0); if ((career == DUEL || scr == S_RIVAL) && cr.rung < RIVALS) l[RIVAL[cr.rung].model] = RIVAL[cr.rung].kit; if (scr != S_RIVAL || mode != CAREER_) l[tune] = cr.begun ? cr.kit : 0;
    if (mode == WON_ && cr.rung == HALF) l[tune] = 2;
}
static int plan_key(void) { if (!career_on) return SLOT; int k = career + event_ * 3 + cr.rung * 3 * EVENTS; for (int i = 0; i < PARTS; i++) k = k * (GRADES + 1) + cr.p[i]; return 1000 + (k * NTUNE + tune) * 8 + way_no * 2 + way_back; }
static void racer_new(int i) {
    model[i] = (u8)(i ? i - 1 : tune); car[i] = tune_of(model[i], level); who[i] = SKILL[i]; name_[i] = NAME[i]; if (!career_on) return; if (!i) { car[0] = tune_parts(tune, cr.p); return; }
    if (career == DUEL) { const Rival *r = &RIVAL[imin(cr.rung, RIVALS - 1)]; model[i] = r->model; car[i] = tune_parts(r->model, r->p); who[i] = r->sk; name_[i] = r->name; }
    else { const u8 g = (u8)event_, p[PARTS] = {g, g, g, g}; model[i] = (u8)((i + cr.races) % NTUNE); car[i] = tune_parts(model[i], p); who[i] = LOCAL[i - 1]; name_[i] = LOCAL_NAME[i - 1]; }
}
static int neon_of(int i) { return i ? career == DUEL && i == 1 && RIVAL[imin(cr.rung, RIVALS - 1)].neon : cr.neon; }
static int engine_sound(void) { return career_on ? (cr.p[ENGINE] >= 2) + (cr.p[ENGINE] >= 5) : level; }
static void cr_tell(const char *s) { said = s; said_t = 60; }
static void career_enter(void) { quick.way_no = way_no; quick.way_back = way_back; quick.tune = tune; quick.level = level; quick.nr = nr; career_on = 1; career = 0; level = STOCK; way_no = 0; nr = NRACE; tune = cr.begun ? cr.model : 0; scr = cr.begun ? S_HOME : S_PICK; cur = cr.begun ? 1 : tune; event_ = imin(cr.rung, EVENTS - 1); said_t = 0; go_mode(CAREER_); }
static void career_leave(void) { career_on = career = 0; way_no = quick.way_no; way_back = quick.way_back; tune = quick.tune; level = quick.level; nr = quick.nr; new_tune = 1; go_mode(TITLE); }
static void career_home(void) { career = 0; page = 0; nr = NRACE; scr = S_HOME; cur = 1; event_ = imin(event_, imin(cr.rung, EVENTS - 1)); go_mode(CAREER_); }
static int open_ways(void) { return imin(cr.rung + 1, 4); }
static int next_way(void) { const int n = open_ways(); return WAY_OPENS[(n - 1 + cr.races) % n] * 2 + (cr.races / n & 1); }
static void career_go(int what) { career = what; nr = what == DUEL ? 2 : NRACE; const int w = what == DUEL ? RIVAL[cr.rung].way * 2 + RIVAL[cr.rung].back : next_way(); way_no = w / 2; way_back = w & 1; want_race = 1; memset(spent, 0, sizeof spent); }
static void career_time(void) { for (int i = 0; i < 2; i++) { if (K[i].done_cs) continue; int b = 0; for (float u = -12; u < 42; u += STEP) b |= fabs1(bend(K[i].s + u)) > 0.014f; spent[i][!b]++; } }
static int part_price(int i, int g) { return PRICE[i][g] * PRICE_OF[cr.model] / 100; }
static void career_finish(void) {
    memset(&res, 0, sizeof res); res.place = place_now; cr.races++; if (career == DUEL) {
        const Rival *r = &RIVAL[cr.rung]; res.won = place_now == 1; res.pay_place = res.won ? r->pay : cr.rung < HALF ? PAY_LOST : PAY_LOST2; cr.tried = 1;
        if (res.won) { if (cr.rung == 0) { if (cr.neon) res.extra = NEON_PRICE; cr.neon = 1; } else if (cr.rung == 1) { if (cr.p[TIRES] >= 2) res.extra = part_price(TIRES, 1); else cr.p[TIRES] = 2; } else if (cr.rung == 2) { if (cr.kit) res.extra = KIT_PRICE; cr.kit = (u8)imax(1, cr.kit); } else if (cr.rung == 3) { if (cr.p[NITRO] >= 5) res.extra = part_price(NITRO, 4); else cr.p[NITRO] = 5; } else if (cr.rung == 4) { if (cr.kit > 1) res.extra = BODY_PRICE; cr.kit = 2; } cr.rung++; cr.tried = 0; event_ = imin(cr.rung, EVENTS - 1); }
    } else {
        res.pay_place = PAY_PLACE[event_][place_now - 1]; { const int l = level; if (event_ >= HALF) level = SPORT; res.medal = medal(K[0].done_cs, 0); level = l; } u8 *md = &cr.medals[event_ % HALF]; const int bit = res.medal + event_ / HALF * 3; if (res.medal && !(*md >> bit & 1)) { *md |= (u8)(1 << bit); res.pay_medal = PAY_MEDAL[res.medal]; }
    }
    res.pay_clean = score.clean * PAY_CLEAN; res.total = res.pay_place + res.pay_medal + res.pay_clean + res.extra; cr.money = imin(999999, cr.money + res.total); cr_save();
}
static int sold(void) { return cr.rung < HALF ? HALF : GRADES; }
static int item_price(int i) { return i < PARTS ? cr.p[i] < sold() ? part_price(i, cr.p[i]) : 0 : i == PARTS ? !cr.kit ? KIT_PRICE : cr.kit == 1 && cr.rung >= HALF ? BODY_PRICE : 0 : cr.neon ? 0 : NEON_PRICE; }
static int item_buy(int i) { const int c = item_price(i); if (!c || cr.money < c) return 0; cr.money -= c; if (i < PARTS) cr.p[i]++; else if (i == PARTS) cr.kit++; else cr.neon = 1; cr_save(); return 1; }
static int cheapest(void) { int m = 0; for (int i = 0; i < PARTS; i++) { const int c = item_price(i); if (c && (!m || c < m)) m = c; } return m; }
static void career_menu(const Keys *k) {
    if (said_t) said_t--; const int ok = k->start, no = k->no; int n = scr == S_PICK ? NTUNE : scr == S_HOME ? 5 : scr == S_GARAGE ? PARTS + 2 : 0; if (n) { if (k->up) cur = (cur + n - 1) % n; if (k->down) cur = (cur + 1) % n; }
    if (scr == S_PICK) { tune = cur; if (ok) { for (int i = 0; i < 8; i++) cr_best[i] = 0; cr = (Career){.begun = 1, .model = (u8)cur, .seq = cr.seq}; cr_save(); scr = S_HOME; cur = 1; event_ = 0; } else if (no) career_leave(); }
    else if (scr == S_HOME) {
        if (cur == 1 && (k->left_p || k->right_p)) event_ = (event_ + (k->right_p ? 1 : cr.rung + EVENTS)) % imin(cr.rung + 1, EVENTS);
        if (no) { career_leave(); return; } if (!ok) return;
        if (cur == 0) { if (cr.rung < RIVALS) { scr = S_RIVAL; tune = RIVAL[cr.rung].model; } } else if (cur == 1) career_go(STREET_RACE); else if (cur == 2) { scr = S_GARAGE; cur = 0; } else if (cur == 3) career_leave(); else { scr = S_AGAIN; }
    }
    else if (scr == S_GARAGE) { if (no) { scr = S_HOME; cur = 1; } else if (ok) { if (item_buy(cur)) cr_tell("FITTED"); else cr_tell(item_price(cur) ? "NOT ENOUGH MONEY YET" : "NOTHING BETTER TO BUY"); } }
    else if (scr == S_RIVAL) { if (ok || no) tune = cr.model; if (ok) career_go(DUEL); else if (no) { scr = S_HOME; cur = 0; } }
    else if (k->up_x) { const u32 q = cr.seq; cr = (Career){.seq = q}; cr_save(); scr = S_PICK; cur = tune = 0; } else if (ok || no) { scr = S_HOME; cur = 1; }
}
static void box(int x, int y, int w, int h, int ink) { for (int r = y; r < y + h; r++) for (int q = 0; q < w; q += 32) row32(x + q, r, w - q < 32 ? ~0u << (32 - (w - q)) : ~0u, ink); }
static void marked(int x, int y, int w, int h) { box(x, y, w, h, 0); box(x + 1, y + 1, w - 2, h - 2, 1); }
static char *add(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static const char *cash(int m) { static char b[4][12]; static int k; char *p = b[k = (k + 1) & 3]; add(add(p, "$"), num(m)); return p; }
static const char *tenths(int t) { static char b[2][12]; static int k; char *p = b[k ^= 1]; if (t <= 0) return "-:--.-"; const char *q = clock_s(t * 10); add(p, q); p[6] = 0; return p; }
static void scale(int x, int y, int st, float has, float then, float his) {
    for (int i = 0; i < 20; i++) { const float t = ((float)i + 0.5f) / 20; const int c = x + i * st, w = st - 1; if (t < has) box(c, y, w, 7, 0); else if (t < then) { box(c, y, w, 7, 0); box(c + 1, y + 1, w - 2, 5, 1); } else box(c, y + 6, w, 1, 0); }
    if (his > 0) { const int c = x + (int)(his * 100); box(c - 3, y - 3, 7, 2, 0); box(c - 1, y - 1, 3, 2, 0); }
}
enum { SCALES = 5 };
static void values(int m, const u8 *p, float *v, float *raw) { static const float LO[SCALES] = {150, 0.35f, 11, 8, 0}, TO1[SCALES] = {250, 1.55f, 21, 20, 9}, TO2[SCALES] = {355, 3.2f, 26, 25, 11}; const float *HI = cr.rung < HALF ? TO1 : TO2;       const Tune t = tune_parts(m, p); const float q[SCALES] = {GTOP[GEARS] * t.top * 3.6f, t.power, t.grip, t.brake, t.boost * root(t.tank)}; for (int i = 0; i < SCALES; i++) { raw[i] = q[i]; v[i] = clampf((q[i] - LO[i]) / (HI[i] - LO[i]), 0.05f, 1); } }
static void scales(int x, int y, int st, int m, const u8 *p, const u8 *then, const Rival *r) { static const char *const N[SCALES] = {"TOP SPEED", "POWER", "GRIP", "BRAKES", "NITRO"}; float a[SCALES], b[SCALES], c[SCALES] = {0}, qa[SCALES], qb[SCALES], qc[SCALES]; values(m, p, a, qa); values(m, then, b, qb); if (r) values(r->model, r->p, c, qc); const int gain = p != then; for (int i = 0; i < SCALES; i++) { put(&SML, N[i], x, y + i * st, 0); scale(x + 74, y + 2 + i * st, gain ? 4 : 5, a[i], b[i], c[i]);
        const int up = (int)((qb[i] / qa[i] - 1) * 100 + 0.5f); if (gain && up > 0) { char s[12]; add(add(add(s, "+"), num(up)), "%"); put(&SML, s, x + 178, y + i * st, 2); } } }
static const char *const ROMAN[GRADES + 1] = {"", " I", " II", " III", " IV", " V", " VI"};
static void draw_career(void) {
    const int small = W < 320, low = H < 200, w = small ? W : 194, x0 = small ? 0 : W - w, x = x0 + 8, xr = W - 8, st = low ? 12 : 16; char b[40]; static const u8 NONE[PARTS]; box(x0, 0, w, H, 1); int y = 6;
    if (scr == S_PICK) {
        static const char *const S[NTUNE] = {"EASY. CHEAP PARTS", "MADE TO SLIDE", "STRONG AND HEAVY"}; put(&MID, "YOUR FIRST CAR", x, y, 0); y += low ? 19 : 26; const int h = low ? 22 : 34; for (int i = 0; i < NTUNE; i++, y += h) { if (i == cur) marked(x - 5, y - 3, w - 6, h - 1); put(&MID, TUNE[i].name, x, y, 0); if (low) put(&SML, S[i], xr, y + 4, 2); else put(&SML, S[i], x, y + 17, 0); }
        scales(x, y + (low ? 3 : 5), low ? 11 : 14, cur, NONE, NONE, 0); put(&SML, "A - TAKE IT", x, H - 13, 0); put(&SML, "B - BACK", xr, H - 13, 2); return;
    }
    if (scr == S_HOME) {
        put(&SML, "THE LADDER", x, y + 3, 0); put(&MID, cash(cr.money), xr, y, 2); y += low ? 19 : 25; const int s2 = low ? 14 : 18;
        const int half = cr.rung < HALF ? 0 : HALF; for (int i = half + HALF - 1; i >= half; i--, y += s2) { const int next = i == cr.rung; if (next) marked(x - 5, y - 3, w - 6, s2); put(&SML, num(i + 1), x, y, 0); put(&SML, RIVAL[i].name, x + 14, y, 0); put(&SML, i < cr.rung ? "BEATEN" : next ? cr.tried ? "BEAT YOU" : "NEXT" : "LATER", xr, y, 2); }
        y += low ? 1 : 4; box(x, y, w - 16, 1, 0); y += low ? 4 : 8;
        for (int i = 0; i < 5; i++, y += low ? 12 : 16) {
            if (i == cur) for (int q = 0; q < 9; q++) row32(x - 7, y + q, ~0u << (31 - (q < 5 ? q : 8 - q)), 0);
            if (i == 0) { if (cr.rung < RIVALS) { add(add(b, "CHALLENGE "), RIVAL[cr.rung].name); put(&SML, b, x, y, 0); put(&SML, cash(RIVAL[cr.rung].pay), xr, y, 2); } else put(&SML, "ALL SIX ARE BEATEN", x, y, 0); }
            else if (i == 1) { char *p = b; if (cr.rung) p = add(p, "< "); p = add(add(p, EVENT[event_]), cr.rung ? " RACE >" : " RACE"); put(&SML, b, x, y, 0); add(add(b, event_ < HALF ? "UP TO " : "TO "), cash(PAY_PLACE[event_][0])); put(&SML, b, xr, y, 2); }
            else put(&SML, i == 2 ? "GARAGE" : i == 3 ? "QUICK RACE" : "START AGAIN", x, y, 0);
        }
        { const int q = next_way(); char *p = add(add(b, "NEXT: "), WAYS[q / 2].name); if (q & 1) add(p, ", BACK"); put(&SML, b, x, H - (low ? 24 : 45), 0); }
        const int c = cheapest(); if (c > cr.money) { add(add(add(b, "NEXT PART: "), cash(c - cr.money)), " TO GO"); put(&SML, b, x, H - (low ? 12 : 30), 0); } else if (c) put(&SML, "A PART CAN BE BOUGHT", x, H - (low ? 12 : 30), 0);
        if (!low && cr.rung < RIVALS) { char *p = add(add(b, "PARTS: YOU "), num(cr_parts(cr.p))); p = add(add(add(p, ", "), RIVAL[cr.rung].name), " "); add(p, num(cr_parts(RIVAL[cr.rung].p))); put(&SML, b, x, H - 15, 0); } return;
    }
    if (scr == S_GARAGE) {
        put(&MID, "GARAGE", x, y - 1, 0); put(&MID, cash(cr.money), xr, y - 1, 2); y += low ? 18 : 24; const int s2 = low ? 11 : 15; u8 then[PARTS]; for (int i = 0; i < PARTS; i++) then[i] = cr.p[i]; if (cur < PARTS && cr.p[cur] < sold()) then[cur]++;
        for (int i = 0; i < PARTS + 2; i++, y += s2) { if (i == PARTS) y += low ? 0 : 3; if (i == cur) marked(x - 5, y - (low ? 2 : 3), w - 6, s2 + (low ? 1 : 0)); put(&SML, i < PARTS ? PART[i] : i == PARTS ? cr.kit && cr.rung >= HALF ? "SUPER BODY" : "BODY KIT" : "NEON", x, y, 0); const int g = i < PARTS ? cr.p[i] : i == PARTS ? cr.kit - (cr.kit && cr.rung >= HALF) : cr.neon, n = i < PARTS ? sold() : 1, w1 = n > HALF ? 5 : 7; for (int q = 0; q < n; q++) { box(x + 98 + q * (w1 + 1) + (n > HALF ? 0 : q), y + 1, w1, 7, 0); if (q >= g) box(x + 99 + q * (w1 + 1) + (n > HALF ? 0 : q), y + 2, w1 - 2, 5, 1); } const int c = item_price(i); put(&SML, c ? cash(c) : "DONE", xr, y, 2); }
        y += low ? 2 : 6; scales(x, y, low ? 10 : 13, tune, cr.p, then, 0); y = H - (low ? 23 : 28);
        if (said_t) put(&SML, said, x, y, 0); else if (item_price(cur) > cr.money) { add(add(add(b, "RACE FOR "), cash(item_price(cur) - cr.money)), " MORE"); put(&SML, b, x, y, 0); } else if (cur >= PARTS) put(&SML, "FOR THE LOOK ONLY", x, y, 0); else if (item_price(cur)) put(&SML, "%: WHAT IT ADDS", x, y, 0);
        put(&SML, "A - BUY", x, H - 13, 0); put(&SML, "B - BACK", xr, H - 13, 2); return;
    }
    if (scr == S_RIVAL) {
        const Rival *r = &RIVAL[cr.rung]; put(&BIG, num(cr.rung + 1), x, y, 0); put(&MID, r->name, x + 20, y, 0); { char *p = add(add(b, TUNE[r->model].name), ", PARTS"); add(p, r->p[TIRES] ? ROMAN[r->p[TIRES]] : ": NONE"); } if (low) put(&SML, b, xr, y + 4, 2); else put(&SML, b, x + 20, y + 17, 0); y += low ? 20 : 37;
        put(&SML, r->about, x, y, 0); y += low ? 11 : st - 3; put(&SML, r->weak, x, y, 0); y += st + 2; put(&SML, "MARKS: YOU", x, y, 0); { add(add(b, "TICK: "), r->name); put(&SML, b, xr, y, 2); } y += st; scales(x, y, low ? 12 : 15, cr.model, cr.p, cr.p, r); y += SCALES * (low ? 12 : 15) + (low ? 0 : 4);
        put(&SML, "BEST LAP", x, y, 0); { const int q = put(&SML, tenths(cr.best[r->way * 2 + r->back]), x + 74, y, 0); put(&SML, tenths(r->lap[r->back]), xr, y, 2); (void)q; } y += st - 2; { char *p = add(add(add(b, "WIN: "), cash(r->pay)), ", "); add(p, r->gift); put(&SML, b, x, y, 0); }
        add(add(b, "ON "), WAYS[r->way].name); put(&SML, b, x, H - (low ? 24 : 30), 0); put(&SML, "A - RACE", x, H - 13, 0); put(&SML, "B - BACK", xr, H - 13, 2); return;
    }
    put(&MID, "START AGAIN?", x, y, 0); y += 30; put(&SML, "THE MONEY, THE PARTS AND", x, y, 0); put(&SML, "THE BEATEN RIVALS ARE LOST.", x, y + 14, 0); put(&SML, "X - LOSE IT ALL", x, y + 42, 0); put(&SML, "A - KEEP IT", x, y + 58, 0);
}
static void career_done(void) {
    const Rival *r = &RIVAL[imin(RIVALS - 1, cr.rung - (career == DUEL && res.won))]; const int duel = career == DUEL, w = 226, x0 = (W - w) / 2, y0 = H < 200 ? 4 : 18, x = x0 + 10, xr = x0 + w - 10; int y = y0 + 8; char b[40]; box(x0, y0, w, H < 200 ? 160 : 170, 1);
    if (duel) { add(add(b, r->name), res.won ? " IS BEATEN" : " WAS FASTER"); put(&MID, b, x, y, 0); y += 20; const int g = K[1].done_cs && K[0].done_cs ? K[1].done_cs - K[0].done_cs : 0; if (g) { const int a = g < 0 ? -g : g; add(add(b, "BY "), signed_cs(a) + 1); add(b + 3 + (a < 1000 ? 4 : 5), " S"); put(&SML, b, x, y, 0); } y += 16; }
    else { put(&BIG, num(res.place), x, y, 0); static const char *const O[4] = {"ST", "ND", "RD", "TH"}; put(&SML, O[res.place - 1], x + 17, y, 0); add(add(b, EVENT[event_]), " RACE"); put(&SML, b, xr, y, 2); put(&SML, clock_s(K[0].done_cs), xr, y + 13, 2); y += 34; }
#define LINE2(a, m) { put(&SML, a, x, y, 0); put(&SML, cash(m), xr, y, 2); y += 13; }
    LINE2(duel ? res.won ? "THE BET" : "FOR THE TRY" : "PLACE", res.pay_place) static const char *const M[4] = {"", "GOLD, FIRST TIME", "SILVER, FIRST TIME", "BRONZE, FIRST TIME"}; if (res.pay_medal) LINE2(M[res.medal], res.pay_medal) { add(add(b, "CLEAN BENDS "), num(score.clean)); LINE2(b, res.pay_clean) } if (res.extra) LINE2("YOU HAD THE PRIZE", res.extra)
    box(x, y, w - 20, 1, 0); y += 5; put(&SML, "NOW", x, y + 3, 0); put(&MID, cash(cr.money), xr, y, 2); y += 21;
    if (duel && !res.won) { char *p = add(add(b, "BENDS "), signed_cs((spent[0][0] - spent[1][0]) * 10 / 3)); add(add(p, "  STRAIGHTS "), signed_cs((spent[0][1] - spent[1][1]) * 10 / 3)); put(&SML, "LOST (+) OR WON (-), SECONDS:", x, y, 0); put(&SML, b, x, y + 13, 0); }
    else if (duel) { add(add(b, "YOU GET "), r->gift); if (!res.extra) put(&SML, b, x, y, 0); if (cr.rung < RIVALS) { add(add(add(add(b, "NEXT: "), RIVAL[cr.rung].name), " ON "), WAYS[RIVAL[cr.rung].way].name); put(&SML, b, x, y + 13, 0); } else put(&SML, "NOBODY IS LEFT TO BEAT", x, y + 13, 0); }
    else { const int c = cheapest(); if (c) { if (c > cr.money) add(add(add(b, "NEXT PART: "), cash(c - cr.money)), " TO GO"); else add(b, "A PART CAN BE BOUGHT"); put(&SML, b, x, y, 0); scale(x + 52, y + 14, 5, (float)imin(cr.money, c) / (float)c, 0, 0); } }
    if (mt > 75 && mt / 16 % 3) put(&SML, duel && res.won ? "A - GO ON" : "A - ONCE MORE     B - LADDER", W / 2, y0 + (H < 200 ? 148 : 156), 1);
}
static void draw_won(void) {
    char b[48]; const int y = H - 62, all = cr.rung == RIVALS; if (mt < 25) return; box(0, y - 4, W, H - y + 4, 1); put(&MID, all ? "THE CITY IS YOURS" : "THE SUPERCAR IS OPEN", W / 2, y, 1); put(&SML, all ? "SIX RIVALS ARE BEATEN" : "PARTS IV TO VI AND THIS BODY", W / 2, y + 20, 1);
    if (all) { char *p = add(add(b, num(cr.races)), " RACES, "); p = add(add(p, num(cr_parts(cr.p))), " PARTS OF "); add(p, num(PARTS * GRADES)); } else add(add(add(b, "THREE MORE RIVALS. NEXT: "), RIVAL[cr.rung].name), ""); put(&SML, b, W / 2, y + 34, 1); if (mt > 60 && mt / 16 % 3) put(&SML, "PRESS A", W / 2, y + 48, 1);
}
