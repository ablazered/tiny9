/* Kettle rigid body. Units are points and updates. The local origin is the middle of the base, with x right and y up. f is the spout side. */
enum { READY, BOIL, POUR, EMPTY };
enum { ALIVE, DROWNED, TOPPLED };
enum { RX = 18, RY = 13, CY = 12, WHISTLE = 24, COOL = 42 };
typedef struct {
    float x, y, vx, vy, a, w, s, aim, charge, power, lid, lidv, shake, grip, extra;
    float lx, ly, la, lvx, lvy, lw;
    float mx, my, ma, ms, mc;
    int f, id, state, t, left, total, over, ko, ko_t, drown, hurt, blink, burst, lean, ghost, look, smirk, off;
} Kettle;
enum { L_BLACK, L_CHECK, L_DIGGER, L_CHINA, L_IRON, L_KING };
static Kettle K[2];
static int poured;
static int ev_gulp, ev_spit, ev_burst, ev_clank, ev_ko, ev_lid;
static float SPEED = 1, VMIN = 1.5f, VMAX = 6.2f, PUSH = 0.05f, HOLD = 0.982f, FEED = 0.8f, LIGHT = 0.45f, TIP = 0.89f, LOOSE = 0.75f, SLIP = 0.06f, AMOUNT = 0.7f;

static float fabs1(float a) { return a < 0 ? -a : a; }
static float fsin(float a) {                        /* a in turns */
    a -= (float)(int)a; if (a < 0) a += 1;
    float s = 1; if (a > 0.5f) { a -= 0.5f; s = -1; }
    float p = a * (0.5f - a) * 16; return s * p * (0.775f + 0.225f * p);
}
static float fcos(float a) { return fsin(a + 0.25f); }
#define RAD(a) ((a) * 0.15915494f)

enum { EXTRA = 60 };
static float weight(const Kettle *k) {
    float full = k->state == EMPTY ? (float)k->t / COOL : k->state == POUR ? (float)k->left / (float)(k->total ? k->total : 1) : 1;
    return LIGHT + (1.2f - LIGHT) * (full > 1 ? 1 : full) + 0.5f * k->extra / EXTRA;
}
static void to_world(const Kettle *k, float lx, float ly, float *x, float *y) {
    float s = fsin(RAD(k->a)), c = fcos(RAD(k->a));
    *x = k->x + lx * c + ly * s; *y = k->y + lx * s - ly * c;
}
static float aim_angle(const Kettle *k) { return k->f > 0 ? k->aim - RAD(k->a) : k->aim + RAD(k->a); }     /* above the horizon, turns */
static void muzzle(const Kettle *k, float *x, float *y) {
    to_world(k, (float)k->f * (13 + 19 * fcos(k->aim)) * k->s, (8 + 19 * fsin(k->aim)) * k->s, x, y);
}

typedef struct { float x, y, vx, vy, r, top; short age, life; int curl; } Puff;
enum { NPUFF = 90 };
static Puff puff[NPUFF];
static int npuff;
static void steam(float x, float y, float vx, float vy, float r, int life) {
    Puff *p;
    if (npuff < NPUFF) p = &puff[npuff++]; else { for (int i = 1; i < NPUFF; i++) puff[i - 1] = puff[i]; p = &puff[NPUFF - 1]; }
    p->x = x; p->y = y; p->vx = vx; p->vy = vy; p->r = 1; p->top = r; p->age = 0; p->life = (short)life; p->curl = (int)(ru() >> 9 & 3); if (p->curl == 3) p->curl = 0;
}
static void steam_step(void) {
    int m = 0;
    for (int i = 0; i < npuff; i++) {
        Puff *p = &puff[i];
        float q = (float)++p->age / (float)p->life;
        if (q >= 1) continue;
        p->x += p->vx; p->y += p->vy; p->vx *= 0.95f; p->vy = p->vy * 0.95f - 0.03f;
        p->r = p->top * (q < 0.3f ? q / 0.3f * (2 - q / 0.3f) : 1 - (q - 0.3f) * (q - 0.3f) * 1.9f);
        if (p->r < 0.7f && q > 0.3f) continue;
        puff[m++] = *p;
    }
    npuff = m;
}
static struct { short x, t; } hot[24];
static int hot_i;
static void hot_step(void) {
    for (int i = 0; i < 24; i++) if (hot[i].t > 0) {
        hot[i].t--;
        if (ru() % 200 < (u32)hot[i].t / 4) {
            int x = hot[i].x + (int)(rs() * 5), y = 0;
            if (x < 1 || x > GW) continue;
            while (y < GH && T(x, y) == AIR) y++;
            if (T(x, y) == KET) continue;
            steam((float)x, (float)y - 1, rs() * 0.15f, -0.35f, 2.5f + 3 * rf(), 26);
        }
    }
}

static int in_body(const Kettle *k, float x, float y, float grow) {
    float dx = x - k->mx, dy = y - k->my, lx = dx * k->mc + dy * k->ms, ly = dx * k->ms - dy * k->mc;
    if (ly < 0.8f - grow) return 0;
    lx /= RX * k->s + grow; ly = (ly - CY * k->s) / (RY * k->s + grow);
    return lx * lx + ly * ly < 1;
}
static void stamp(Kettle *k, int force) {
    if (!force && fabs1(k->x - k->mx) + fabs1(k->y - k->my) < 0.45f && fabs1(k->a - k->ma) < 0.03f) return;
    int x0 = (int)(k->x < k->mx ? k->x : k->mx) - 22, x1 = (int)(k->x > k->mx ? k->x : k->mx) + 23, y0 = (int)(k->y < k->my ? k->y : k->my) - 32, y1 = (int)(k->y > k->my ? k->y : k->my) + 20;
    int mine = KET | (k->id ? 16 : 0), water = 0, mud = 0;
    k->mx = k->x; k->my = k->y; k->ma = k->a; k->ms = fsin(RAD(k->ma)); k->mc = fcos(RAD(k->ma));
    if (x0 < 1) x0 = 1;
    if (x1 > GW) x1 = GW;
    if (y0 < 0) y0 = 0;
    if (y1 >= GH) y1 = GH - 1;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        int c = C(x, y), in = !k->ghost && in_body(k, (float)x + 0.5f, (float)y + 0.5f, 0);
        if (c == mine) { if (!in) put(x, y, AIR); continue; }
        if (!in) continue;
        int t = c & TYPE;
        if (t == AIR) put(x, y, mine);
        else if (t == WATER) { put(x, y, mine); water++; }
        else if (t == MUD) { put(x, y, mine); mud++; }
    }
    float v = fabs1(k->vx) + fabs1(k->vy);
    for (int i = 0; i < 2; i++) {
        int n = i ? water - water / 2 : water / 2, m = i ? mud - mud / 2 : mud / 2, x = (int)(k->x + (float)(i ? 1 : -1) * (RX + 2) * k->s);
        for (; n > 0 && v > 1.2f; n--) if (!spawn(WATER, 1, (float)x, k->y - 6 * k->s, (float)(i ? 1 : -1) * (0.3f + rf() * v * 0.6f), -v * (0.3f + 0.7f * rf()))) break;
        place(WATER, n, x, (int)k->y - 3); place(MUD, m, x, (int)k->y - 1);
    }
}

static int ground_at(float x, float y) {
    int i = (int)x, j = y < 0 ? -1 : (int)y;
    if (i < 1 || i > GW) return ROCK;
    if (j < 0) return 0;
    if (j >= GH) return ROCK;
    int t = T(i, j); return SOLID(t) ? t : 0;
}
static void body_step(Kettle *k) {
    enum { SUB = 3 };
    const float dt = 1.0f / SUB, inertia = 150 * k->s * k->s;
    for (int it = 0; it < SUB; it++) {
        float s = fsin(RAD(k->a)), c = fcos(RAD(k->a)), fx = 0, fy = GRAV * (k->drown > 0 ? 0.6f : 1), tq = 0;
        float gx = k->x + 9 * k->s * s, gy = k->y - 9 * k->s * c;
        for (int i = 0; i < 19; i++) {
            float lx, ly, ix, iy;
            if (i < 11) { lx = (float)(i - 5) * 2.5f * k->s; ly = 0; ix = 0; iy = 1; }
            else { static const float U[8][2] = {{1, 0}, {0.87f, 0.5f}, {0.5f, 0.87f}, {0, 1}, {-0.5f, 0.87f}, {-0.87f, 0.5f}, {-1, 0}, {0, 1}};
                const float *u = U[i - 11]; lx = u[0] * RX * k->s; ly = (CY + u[1] * RY) * k->s; ix = -u[0]; iy = -u[1]; }
            float wx = k->x + lx * c + ly * s, wy = k->y + lx * s - ly * c;
            int t = ground_at(wx, wy);
            if (!t) continue;
            float nx = ix * c + iy * s, ny = ix * s - iy * c, d = 0;
            float px = wx, py = wy;
            while (d < 7 && ground_at(px + nx, py + ny)) { px += nx; py += ny; d += 1; }
            d += ny < -0.8f ? py - (float)(int)py : 0.5f;
            float rx = wx - gx, ry = wy - gy, vx = k->vx - k->w * ry, vy = k->vy + k->w * rx, vn = vx * nx + vy * ny;
            float kn = t == MUD ? 0.022f : 0.05f, fn = kn * d - 0.11f * vn;
            if (fn < 0) fn = 0;
            if (fn > 1.2f) fn = 1.2f;
            float tx = -ny, ty = nx, vt = vx * tx + vy * ty, mu = t == MUD ? SLIP : 0.75f, ft = -vt * 0.12f;
            if (ft > mu * fn) ft = mu * fn;
            if (ft < -mu * fn) ft = -mu * fn;
            float qx = nx * fn + tx * ft, qy = ny * fn + ty * ft;
            fx += qx; fy += qy; tq += rx * qy - ry * qx;
        }
        k->vx += fx * dt; k->vy += fy * dt; k->w += tq / inertia * dt;
        k->vx *= 0.995f; k->w *= 0.985f;
        gx += k->vx * dt; gy += k->vy * dt; k->a += k->w * dt;
        s = fsin(RAD(k->a)); c = fcos(RAD(k->a));
        k->x = gx - 9 * k->s * s; k->y = gy + 9 * k->s * c;
        static const signed char PT[5][2] = {{33, 8}, {27, 24}, {0, 41}, {-26, 14}, {-20, 2}};
        float in = 0;
        for (int i = 0; i < 5; i++) { float x = k->x + ((float)(PT[i][0] * k->f) * c + (float)PT[i][1] * s) * k->s; if (x + in < 1) in = 1 - x; if (x + in > (float)GW + 1) in = (float)GW + 1 - x; }
        k->x += in; if (in * k->vx < 0) k->vx = 0;
    }
    int dry = 0;
    for (int i = -5; i <= 5; i++) {
        float x, y; to_world(k, (float)i * 2.5f * k->s, 0, &x, &y);
        int t = 0; for (int j = -1; j < 4 && !t; j++) t = ground_at(x, y + (float)j);
        dry += t == EARTH || t == ROCK || t == WOOD;
    }
    k->grip += ((float)dry / 11 - k->grip) * 0.2f;
}

static void meet(void) {
    float dx = K[1].x - K[0].x, dy = K[1].y - K[0].y, r = 2 * (RX + 1) * K[0].s, d = dx * dx + dy * dy * 1.9f;
    if (d >= r * r || K[0].ghost || K[1].ghost) return;
    d = root(d) + 0.1f; float q = (r - d) / r * 0.5f * (dx < 0 ? -1.0f : 1.0f); K[0].vx -= q; K[1].vx += q;
}
static int body_hit(Part *p) {
    for (int i = 0; i < 2; i++) {
        Kettle *k = &K[i];
        if (k->ghost || fabs1(p->x - k->mx) > 24 || !in_body(k, p->x, p->y, 1.2f)) continue;
        if (p->kind != WATER) return 0;
        float m = p->mass, sp = root(p->vx * p->vx + p->vy * p->vy);
        if (p->mass > 1) {
            if (!k->ko && sp > 2) { k->hurt = 14; if (p->owner == !i) K[!i].smirk = 34; }
            /* On dry earth under the whole base, the jet only rocks the kettle. On mud or over a hole, the jet moves the kettle. */
            float j = m * PUSH / (k->s * k->s * (k->s > 1 ? k->s * k->s : 1) * weight(k)), g = (k->grip - LOOSE) * 5; g = g < 0 ? 0 : g > 1 ? 1 : g;
            k->w += ((p->x - k->x) * p->vy * 0.4f - (p->y - (k->y - 9)) * p->vx) * j * 0.004f * (1 - TIP * g);
            k->vx += p->vx * j * (1 - HOLD * g); k->vy += p->vy * j * 0.4f;
            k->shake = 2; ev_clank++;
            if (one_in(3)) steam(p->x, p->y, -p->vx * 0.1f + rs() * 0.5f, -0.6f - rf() * 0.5f, 4 + 4 * rf(), 24);
        }
        int left = p->mass;
        if (p->mass > 1 && !k->ko && (k->state == EMPTY || k->extra < EXTRA)) {
            int in = (int)((float)p->mass * FEED + rf());
            if (in > left) in = left;
            left -= in; poured -= in; ev_gulp += in;
            if (k->state == EMPTY) k->t += in; else k->extra += (float)in;
        }
        for (int q = 0; q < 3 && left > 1; q++) {
            float nx = p->x - k->x, ny = p->y - (k->y - CY * k->s), n = 1 / root(nx * nx + ny * ny + 0.1f);
            if (spawn(WATER, 1, p->x + nx * n * 3, p->y + ny * n * 3, nx * n * (0.8f + rf()) + rs() * 0.7f, ny * n * (0.8f + rf()) - 0.5f - rf())) left--;
        }
        place(WATER, left, (int)p->x, (int)p->y);
        return 1;
    }
    return 0;
}

static void kettle_new(Kettle *k, int id, float x, float y) {
    float s = (float)GH / 120;
    s = s < 0.8f ? 0.8f : s > 1.12f ? 1.12f : s;
    *k = (Kettle){0};
    k->id = id; k->f = id ? -1 : 1; k->x = x; k->y = y; k->s = s; k->aim = 0.125f; k->mx = x; k->my = y; k->grip = 1;
    stamp(k, 1);
}
static void emit_jet(Kettle *k, int n, int first) {
    float an = aim_angle(k), v = (VMIN + (VMAX - VMIN) * k->power) * SPEED * (0.94f + 0.06f * (float)k->left / (float)k->total), x, y;
    float cx = (float)k->f * fcos(an), cy = -fsin(an);
    muzzle(k, &x, &y);
    for (int i = 0; i < n && k->left > 0; i++) {
        int m = k->left < 4 ? k->left : 4; float q = (float)i / (float)n, u = v * (1 + rs() * 0.012f);
        Part *p = spawn(WATER, m, x + cx * u * (1 - q), y + cy * u * (1 - q), cx * u, cy * u);
        if (!p) break;
        poured += m; p->owner = (u8)k->id; p->link = !(first && i == 0); k->left -= m;
        k->vx -= cx * v * 0.0016f; k->w += cx * v * 0.00006f;
    }
}
static void lid_off(Kettle *k) {
    k->off = 1; to_world(k, 0, 25 * k->s, &k->lx, &k->ly); k->la = k->a; k->lvx = k->vx + rs() * 0.8f - (float)k->f * 0.9f; k->lvy = k->ko == TOPPLED ? -4.4f : -3.4f; k->lw = (rf() < 0.5f ? 1 : -1) * (0.3f + 0.2f * rf());
    for (int i = 0; i < 7; i++) steam(k->lx + rs() * 6, k->ly, rs() * 1.2f, -0.8f - rf(), 5 + 6 * rf(), 44);
}
static void lid_step(Kettle *k) {
    int t = ground_at(k->lx, k->ly + 2); if (!t && k->ly > 0 && k->ly < (float)GH && T((int)k->lx, (int)k->ly) == WATER) t = WATER;
    k->lvy += t == WATER ? -0.12f : GRAV;
    if (t == WATER) { k->lvy *= 0.85f; k->lvx *= 0.95f; k->la *= 0.9f; k->lw *= 0.8f; }
    else if (t && k->lvy > 0) {
        if (k->lvy > 0.7f) ev_lid++;
        k->lvy = k->lvy > 0.7f ? -k->lvy * 0.5f : 0; k->lvx *= 0.8f; k->lw *= 0.7f; if (k->lvy == 0) { k->la *= 0.7f; k->lw = 0; }
        while (k->ly > 1 && ground_at(k->lx, k->ly + 1)) k->ly -= 1;
    }
    k->lx += k->lvx; k->ly += k->lvy; k->la += k->lw;
    if (k->lx < 12) { k->lx = 12; k->lvx = fabs1(k->lvx) * 0.5f; }
    if (k->lx > (float)GW - 11) { k->lx = (float)GW - 11; k->lvx = -fabs1(k->lvx) * 0.5f; }
}
/* hold: the boil button, turn: the spout up (1) or down (-1) */
static void kettle_step(Kettle *k, int hold, int turn) {
    if (k->ko) {
        k->ko_t++; k->charge *= 0.9f; k->lid += k->lidv;
        if (k->ko != DROWNED && k->ko_t < 70 && one_in(3)) { float x, y; to_world(k, rs() * 6, 24 * k->s, &x, &y); steam(x, y, rs() * 0.3f, -0.7f, 4 + 5 * rf(), 36); }
    } else {
        k->aim += (float)turn * 0.0042f;
        k->aim = k->aim < 0.03f ? 0.03f : k->aim > 0.235f ? 0.235f : k->aim;
        k->t++;
        float x, y;
        switch (k->state) {
        case READY: if (hold) { k->state = BOIL; k->t = 0; k->charge = 0; k->over = 0; } break;
        case BOIL:
            if (k->charge < 1) k->charge += 1.0f / 44; else { k->charge = 1; k->over++; }
            if (!hold || k->over > WHISTLE) {
                k->power = k->charge; k->total = k->left = (int)((50 + 130 * k->charge) * AMOUNT + k->extra); k->extra = 0; k->t = 0; k->state = POUR; k->burst = 0;
                if (k->over > WHISTLE) {
                    k->burst = 1; k->hurt = 40; k->shake = 4; ev_burst++; k->lidv = 2.6f;
                    to_world(k, 0, 27 * k->s, &x, &y);
                    while (k->left > 0) { int m = k->left < 3 ? k->left : 3; k->left -= m; poured += m; Part *p = spawn(WATER, m, x + rs() * 5, y, rs() * 1.9f + k->vx, -2.2f - rf() * 2.6f); if (!p) { place(WATER, m, (int)x, (int)y); } }
                    for (int i = 0; i < 9; i++) steam(x + rs() * 8, y, rs() * 1.4f, -1 - rf(), 7 + 6 * rf(), 50);
                } else ev_spit++;
            }
            break;
        case POUR:
            if (k->left > 0) emit_jet(k, 3, k->t == 1);
            if (k->t % 2) { muzzle(k, &x, &y); steam(x, y, (float)k->f * (0.5f + rf()), -0.3f - 0.4f * rf(), 3 + 4 * rf(), 24); }
            k->charge = k->total ? k->power * (float)k->left / (float)k->total : 0;
            if (k->left <= 0) { k->state = EMPTY; k->t = 0; k->charge = 0; }
            break;
        default: if (k->t > COOL + (k->burst ? 25 : 0)) { k->state = READY; k->t = 0; } break;
        }
        float q = k->charge;
        if (k->state == BOIL) {
            if (rf() < 0.15f + q * 0.8f) { muzzle(k, &x, &y); steam(x, y, (float)k->f * (0.3f + 1.3f * q) * (0.7f + 0.5f * rf()), -0.5f - 1.7f * q, (2.5f + 10 * q) * (0.45f + 0.55f * rf()), 24 + (int)(34 * q)); }
            if (q > 0.35f && rf() < q * 0.7f) { to_world(k, rs() * 8 * k->s, 25 * k->s, &x, &y); steam(x, y, rs() * 0.4f - 0.3f * (float)k->f, -0.8f - 1.5f * q, (3 + 8 * q) * (0.5f + 0.5f * rf()), 26 + (int)(22 * q)); }
            if (k->lid <= 0 && rf() < q * 0.6f) k->lidv = 0.7f + q * 1.7f * rf();
        }
        k->lid += k->lidv; k->lidv -= 0.3f;
        if (k->lid < 0) { k->lid = 0; k->lidv = k->lidv < -0.9f ? -k->lidv * 0.35f : 0; }
        float ex, ey; int n = 0, open = 0; to_world(k, 0, 17 * k->s, &ex, &ey);
        if (ey >= 0 && ey < (float)GH) for (int i = -1; i <= 1; i += 2) {
            int xx = (int)ex, yy = (int)ey; while (xx > 0 && xx <= GW && (C(xx, yy) & TYPE) == KET) xx += i;
            if (T(xx, yy) == WATER) n++; else if (T(xx, yy) == AIR) open = 1;
        }
        if (n && !open) k->drown++; else if (k->drown > 0) k->drown--;
        if (fabs1(k->a) > 0.8f) k->lean += fabs1(k->a) > 1.15f ? 26 : 1; else k->lean = 0;
        int cause = k->drown > 36 ? DROWNED : k->lean > 25 ? TOPPLED : 0;
        if (cause && !K[!k->id].ko) {                k->ko = cause; k->ko_t = 0; k->state = EMPTY; k->charge = 0; k->lidv = cause == TOPPLED ? 3 : 0.6f; ev_ko = cause; k->hurt = 0; }
    }
    if (k->ko && !k->off && k->ko_t == (k->ko == TOPPLED ? 1 : 26)) lid_off(k);
    if (k->off) lid_step(k);
    if (k->smirk > 0) k->smirk--;
    if (k->hurt > 0) k->hurt--;
    k->shake *= 0.85f;
    if (k->blink > 0) k->blink--; else if (one_in(90)) k->blink = 4;
    body_step(k);
    stamp(k, 0);
}
