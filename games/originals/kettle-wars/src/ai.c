typedef struct { int wait, mode, shots, dig; float aim, want, bias, skill, foot; int full; } Ai;
static Ai ai[2];
static float PRY = 0.85f;                            /* Below this grip value, pushing is the better choice. */
static void ai_new(Ai *a, float skill) { *a = (Ai){0}; a->skill = skill; a->foot = skill > 0.55f ? 2 : 0.5f;         /* foot: how often the AI aims at the ground under the rival. With 2, the AI digs first, then pushes. */ a->wait = 20 + (int)(ru() % 40); a->bias = (ru() & 64 ? 1 : -1) * (1.3f - 1.1f * skill); }

/* Returns the charge that sends a jet from the kettle to (tx, ty) at this aim, or -1 if the target is out of reach or behind a hill. */
static float solve(const Kettle *k, float aim, float tx, float ty) {
    Kettle q = *k; q.aim = aim;
    float x, y, an = aim_angle(&q), c = fcos(an), s = fsin(an); muzzle(&q, &x, &y);
    float dx = (tx - x) * (float)k->f, dy = y - ty;
    if (dx < 6 || c < 0.05f) return -1;
    float d = dx * s / c - dy;
    if (d <= 0.5f) return -1;
    float v = root(GRAV * dx * dx / (2 * c * c * d)), ch = (v / SPEED / 0.97f - VMIN) / (VMAX - VMIN);
    if (ch < 0.05f || ch > 1.02f) return -1;
    float px = x, py = y, vx = v * c * (float)k->f, vy = -v * s;
    for (int i = 0; i < 160; i++) {
        vy += GRAV; px += vx; py += vy;
        if ((px - tx) * (float)k->f > -9) return ch;
        if (i > 2 && ground_at(px, py)) return -1;
    }
    return -1;
}
static void ai_step(Ai *a, const Kettle *k, const Kettle *o, int *hold, int *turn) {
    const float skill_ = a->skill;
    *hold = 0; *turn = 0;
    if (k->ko || o->ko) return;
    if (k->state == BOIL) { *hold = k->charge < a->want; return; }
    if (k->state != READY) { a->mode = 0; return; }
    if (!a->mode) {
        float tx = o->x, ty = o->y - 9 * o->s, best = -1, ba = 0.13f; if (!a->shots || one_in(5)) a->dig = rf() < a->foot; if (a->foot > 1) a->dig = o->grip > PRY || (a->foot > 2 && o->state != BOIL && o->state != POUR); int foot = a->dig;
        if (foot) { tx = o->x + (float)o->f * 17 * o->s; ty = o->y + 2; }
        for (int i = 0; i < 9; i++) {
            float an = 0.05f + 0.02f * (float)i, ch = solve(k, an, tx, ty), sc = ch < 0 ? -1 : 1 - fabs1(an - 0.12f) * 3 + rf() * 0.35f - (ch > 0.95f && !a->full ? 0.3f : 0); if (a->full && !foot && ch > 0) sc = 1 + ch;
            if (sc > best) { best = sc; ba = an; a->want = ch; }
        }
        if (best < 0) { ba = 0.17f + rf() * 0.04f; a->want = 0.7f + 0.3f * rf(); }
        a->aim = ba; a->mode = 1; a->shots++;
        a->bias *= 0.85f - 0.4f * skill_;
        a->want *= 1 + a->bias * 0.3f + rs() * (0.20f - 0.17f * a->skill);
        if (a->want > 1) a->want = one_in(12) ? 2 : 1;
        if (a->want < 0.08f) a->want = 0.08f;
        a->wait = 8 + (int)(rf() * (50 - 40 * a->skill));
    }
    float d = a->aim - k->aim;
    if (fabs1(d) > 0.005f) { *turn = d > 0 ? 1 : -1; return; }
    if (a->full && o->state != EMPTY && a->wait > -75) { a->wait--; return; }
    if (a->wait-- <= 0) *hold = 1;
}

static const struct { u8 look, full; float skill, foot; } RIVAL[] = {{L_CHECK, 0, 0, 0.5f}, {L_DIGGER, 0, 0.4f, 0.9f}, {L_CHINA, 1, 0.85f, 0.25f}, {L_IRON, 0, 0.8f, 3}, {L_KING, 0, 1, 2}};
enum { NRIVAL = 5 };
static void ai_rival(Ai *a, int n) { ai_new(a, RIVAL[n].skill); a->foot = RIVAL[n].foot; a->full = RIVAL[n].full; }
