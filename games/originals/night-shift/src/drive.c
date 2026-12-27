/* Car physics in meters, seconds and radians. Angles are clockwise, "side" is to the right. Forces are per kilogram, so they are accelerations. */
enum { GEARS = 6 };
typedef struct { int left, right, gas, brake, nos, hand, up, down, start, sel, menu, left_p, right_p, no, up_x; } Keys;                  /* no: B is newly pressed. up_x: X is newly pressed. */
typedef struct {
    const char *name;
    float grip, aero, front, rear;                  /* Grip at rest in m/s2, its increase with speed squared, and the share of each axle. */
    float slide, peak;                              /* slide: share of the grip left when a tire slides. peak: slip (side speed / forward speed) at maximum grip. */
    float turn2, high;                              /* turn2: resistance to turning, m2. high: load transfer between the axles at 1 m/s2. */
    float up, down;                                 /* Steering speed to a side and back, in full turns to the lock per second. */
    float steer;                                    /* A held direction steers to this share of the best slip of the front tires. */
    float power, top, boost;                        /* power: engine power, 1 is usual. top: speeds of all gears, 1 is 227 km/h in the last gear. boost: push of the nitro, m/s2. */
    float brake, bias, rwd;                         /* brake: m/s2. bias: front share of the brakes. rwd: rear share of the engine. */
    float damp, damp_max;                           /* Help 1: a moment against turning faster than the direction of travel turns (1/s) and its limit (rad/s2). */
    float angle, hold;                              /* Help 2: the car does not turn beyond this angle to the direction of travel. hold: strength of this limit, 1/s2. */
    float spin, bite;                               /* In a slide. spin: side grip that the gas takes from the rear tires. bite: extra grip of all four tires. */
    float burst;                                    /* Push out of a slide, m/s2. */
    float tank;                                     /* Nitro duration, 1 is 5.5 s. */
} Tune;
typedef struct {
    float x, z, fs, fc, vx, vz, r;                  /* Position, heading (sine and cosine), velocity, turn rate. */
    float wheel, delta, v, fwd, slip, side_a, long_a, rpm, nitro, boost, charge, burst_t, slide_v, help, rear_x;      /* slip: angle from travel direction to nose. help: help strength, 0 to 1. slide_v: speed at slide start. rear_x: rear slip, 1 is max grip. */
    float s, o, h, dist, y_slope, lane, roll, pitch;      /* On the road (game.c): meters along, meters to the right, heading against the road. lane: of a taxi. roll, pitch: body lean for drawing. */
    float turn_f, turn_r, rate_f, rate_r;           /* Wheels, for drawing only: rotation in turns, and rotation speed in turns per step. */
    int gear, shift, down_t, nos_on, gas_on, brake_on, hand_on, manual, ev_shift, exact, lap, done_cs, hit, wall_t, lost_t, lamp;
} Car;
#define DT (1.0f / 30)
enum { SUB = 4 };
#define AX 1.27f
static const float GTOP[GEARS + 1] = {0, 13.5f, 22.5f, 32, 42, 52, 63};                        /* Speed of each gear at the end of the scale, m/s. */
enum { NTUNE = 3, STOCK = 0, SPORT, SUPER };
static const Tune TUNE[NTUNE] = {
    {.name = "KOMA", .grip = 20.4f, .aero = 0.0008f, .front = 0.97f, .rear = 1.12f, .slide = 0.88f, .peak = 0.10f, .turn2 = 1.10f, .high = 0.09f, .up = 11, .down = 14, .steer = 0.95f, .power = 1.00f, .top = 0.97f, .boost = 6.0f, .brake = 19.0f, .bias = 0.58f, .rwd = 0.25f, .damp = 9, .damp_max = 9, .angle = 0.22f, .hold = 60, .spin = 0, .bite = 0, .burst = 0, .tank = 1},
    {.name = "KAGE", .grip = 15.8f, .aero = 0.0012f, .front = 1.02f, .rear = 1.03f, .slide = 0.80f, .peak = 0.12f, .turn2 = 1.35f, .high = 0.17f, .up = 10, .down = 11, .steer = 0.90f, .power = 1.07f, .top = 1, .boost = 6.5f, .brake = 15, .bias = 0.42f, .rwd = 1, .damp = 7, .damp_max = 4.5f, .angle = 0.66f, .hold = 40, .spin = 0.36f, .bite = 0.18f, .burst = 8, .tank = 1},
    {.name = "TETSU", .grip = 15.0f, .aero = 0.0018f, .front = 0.98f, .rear = 1.06f, .slide = 0.76f, .peak = 0.13f, .turn2 = 2.10f, .high = 0.15f, .up = 7, .down = 7, .steer = 0.92f, .power = 1.48f, .top = 1.06f, .boost = 7.5f, .brake = 14, .bias = 0.70f, .rwd = 0.9f, .damp = 5, .damp_max = 4, .angle = 0.85f, .hold = 30, .spin = 0.36f, .bite = 0.04f, .burst = 0, .tank = 1},
};
static const struct { const char *name; float power, top, boost, grip, aero, brake; } LEVEL[] = {
    {"STOCK", 0.60f, 0.77f, 0.60f, 0.86f, 0.5f, 0.84f}, {"SPORT", 1, 1, 1, 1, 1, 1}, {"SUPERCAR", 2.10f, 1.46f, 1.35f, 1.22f, 2.2f, 1.25f},
};
static Tune tune_of(int model, int level) {
    Tune t = TUNE[model]; t.power *= LEVEL[level].power; t.top *= LEVEL[level].top; t.boost *= LEVEL[level].boost; t.grip *= LEVEL[level].grip; t.aero *= LEVEL[level].aero; t.brake *= LEVEL[level].brake; return t;
}
#define FAST(t) (GTOP[GEARS] * (t)->top * 1.10f)
INL float sinp(float a) { const float q = a * a; return a * (1 - q * (0.1666667f - q * 0.0083333f)); }                /* Valid to 1 radian. */
INL float cosp(float a) { const float q = a * a; return 1 - q * (0.5f - q * 0.0416667f); }
static float angle_of(float s, float c) {
    const float a = fabs1(s), b = fabs1(c); if (a + b < 1e-6f) return 0; const float t = a < b ? a / b : b / a; float r = t * (0.99997726f + t * t * (-0.33262347f + t * t * (0.19354346f + t * t * (-0.11643287f + t * t * (0.05265332f - t * t * 0.01172120f)))));
    if (a >= b) r = 1.5707963f - r; if (c < 0) r = 3.1415927f - r; return s < 0 ? -r : r;
}
INL float hold_of(float x, float slide) { return x < 1 ? x * (2 - x) : 1 - (1 - slide) * fmin1(1, (x - 1) * 0.5f); }  /* Share of the grip of a tire whose slip is x times the best slip. */
static void car_at(Car *c, float x, float z, float s, float co, float v) { c->x = x; c->z = z; c->fs = s; c->fc = co; c->vx = s * v; c->vz = co * v; c->v = c->fwd = v; c->r = c->wheel = c->delta = c->slip = 0; }
static void gearbox(Car *c, const Keys *k, const Tune *t) {
    const float fwd = c->fwd / t->top, r = fwd / GTOP[c->gear]; c->ev_shift = c->exact = 0; if (c->shift > 0) c->shift--; if (c->down_t) c->down_t--;
    if (c->manual) {
        if (k->up && c->gear < GEARS && !c->shift) { if (r > 0.88f && r < 0.985f && !c->down_t) { c->exact = 1; c->vx += c->fs * 0.7f; c->vz += c->fc * 0.7f; c->nitro = fmin1(1, c->nitro + 0.03f); } c->gear++; c->shift = 4; c->ev_shift = 1; }
        if (k->down && c->gear > 1 && !c->shift && fwd < GTOP[c->gear - 1] * 1.02f) { c->gear--; c->shift = 3; c->ev_shift = 1; c->down_t = 90; }
    } else if (!c->shift) { if (r > 0.96f && c->gear < GEARS) { c->gear++; c->shift = 5; c->ev_shift = 1; } else if (c->gear > 1 && fwd < GTOP[c->gear - 1] * 0.80f) { c->gear--; c->shift = 4; c->ev_shift = 1; } }
    float want = fmax1(0.14f, fabs1(fwd) / GTOP[c->gear]); if (c->gas_on && c->gear == 1) want = fmax1(want, 0.5f); if (c->gas_on && c->rear_x > 1) want = fmin1(1.02f, want + 0.05f * fmin1(2, c->rear_x));
    c->rpm += (want - c->rpm) * 0.45f; if (c->rpm > 1) c->rpm = 0.98f + 0.02f * (float)(c->shift & 1);
}
#define ROUND 0.49f                                 /* Wheel turns per meter. */
INL float part_of(float x) { return x - (float)flo(x); }
static void car_step(Car *c, const Keys *k, const Tune *t) {
    const float h = DT / SUB; const int st = k->right - k->left; c->gas_on = k->gas; c->brake_on = k->brake; c->hand_on = k->hand;
    c->nos_on = k->nos && c->nitro > (c->nos_on ? 0 : 0.10f) && c->fwd > 8; if (c->nos_on) c->nitro = fmax1(0, c->nitro - DT / (5.5f * t->tank)); else c->nitro = fmin1(1, c->nitro + 0.0006f);
    const int gas = k->gas || c->nos_on;
    c->help = 0; float sa = 0, la = 0, rx = 0; int lock_f = 0, lock_r = 0, spin_f = 0, spin_r = 0;
    for (int n = 0; n < SUB; n++) {
        const float want = (float)st, rate = (want == 0 || want * c->wheel < 0 ? t->down : t->up) * h / (1 + c->v * 0.010f); c->wheel += clampf(want - c->wheel, -rate, rate);
        const float fs = c->fs, fc = c->fc, vf = c->vx * fs + c->vz * fc, vs = c->vx * fc - c->vz * fs, v2 = vf * vf + vs * vs, v = root(v2); 
        const float q = fabs1(vf) / (GTOP[c->gear] * t->top); float eng = 0, brk = 0;
        if (gas) eng = (q < 1 ? 1 - 0.25f * q * q : 0) * t->power * (14.4f / (1 + 0.115f * (float)(c->gear * c->gear))) * (c->shift ? 0.25f : 1);
        if (c->nos_on && vf < FAST(t)) eng += t->boost;
        if (k->brake) { if (vf > 0.6f) brk = fmin1(t->brake, vf / h); else if (!k->gas) eng = vf > -8 ? -5 : t->brake; }
        if (c->burst_t > 0) { c->burst_t -= h; if (v < c->slide_v) eng += t->burst; }
        const float drag = 0.35f + 0.0002f * v2 + (gas ? 0 : 0.0009f * v2);
        const float vfs = vs + AX * c->r, vrs = vs - AX * c->r, xr = fabs1(vrs) / (fabs1(vf) + 1.5f) / t->peak, sl = clampf(xr - 1, 0, 1), g = (t->grip + t->aero * v2) * (1 + t->bite * sl), move = clampf(c->long_a * t->high / 9.8f, -0.32f, 0.32f), cf = g * t->front * (0.5f - move), cr = g * t->rear * (0.5f + move);
        const float base = fmax1(fabs1(vf), 4); float d = angle_of(vfs, base) + c->wheel * t->peak * t->steer * (1 + 9 / (4 + v)); d = clampf(d, -1, 1); if (vf < 0) d = c->wheel * 0.45f;
        c->delta = d; const float ds = sinp(d), dc = cosp(d), wl = vf * dc + vfs * ds, ws = vfs * dc - vf * ds;
        const float bf = fmin1(brk * t->bias, cf * 0.90f), ef = clampf(eng * (1 - t->rwd), -cf * 0.7f, cf * 0.7f), lf = ef - bf;
        lock_f += brk * t->bias > cf * 0.90f; lock_r += k->hand || brk * (1 - t->bias) > cr * 0.90f; spin_f += eng * (1 - t->rwd) > cf * 0.7f; spin_r += !k->hand && eng * t->rwd > cr * 0.75f;
        float yf = hold_of(fabs1(ws) / (fabs1(wl) + 1.5f) / t->peak, t->slide) * root(cf * cf - lf * lf); yf = fmin1(yf, fabs1(ws) * 0.42f / h); if (ws > 0) yf = -yf;
        float lr, yr; const float sp = gas && c->wheel * vrs < 0 ? t->spin * sl : 0; eng *= 1 + sp;
        if (k->hand && v > 0.5f) { const float w = root(vf * vf + vrs * vrs) + 0.01f, m = fmin1(cr * t->slide, w * 0.42f / h) / w; lr = -vf * m; yr = -vrs * m; rx = fmax1(rx, 2); }
        else { lr = clampf(eng * t->rwd, -cr * 0.75f, cr * 0.75f) - fmin1(brk * (1 - t->bias), cr * 0.90f); yr = hold_of(xr, t->slide) * root(cr * cr - lr * lr) * (1 - sp); yr = fmin1(yr, fabs1(vrs) * 0.42f / h); if (vrs > 0) yr = -yr; rx = fmax1(rx, xr); }
        const float af = lf * dc - yf * ds + lr - (vf > 0 ? drag : -drag) * fmin1(1, fabs1(vf)) - 9.8f * c->y_slope, as = yf * dc + lf * ds + yr; float m = (yf * dc + lf * ds - yr) * AX / t->turn2;
        if (vf > 3) {
            const float way = as / fmax1(v, 6), over = c->r - way, b = -vs / fmax1(vf, 4); float a = -clampf(over * t->damp, -t->damp_max, t->damp_max) * (k->hand ? 0.15f : 1);
            if (fabs1(b) > t->angle && b * over > -0.2f) a -= clampf((fabs1(b) - t->angle) * t->hold, 0, 14) * (b > 0 ? 1 : -1);
            if (a * c->r > 0) a = 0;
            m += a; c->help = fmax1(c->help, clampf(fabs1(a) / 8, 0, 1));
        } else c->r *= 1 - 3 * h;
        c->vx += (fs * af + fc * as) * h; c->vz += (fc * af - fs * as) * h; c->r = clampf(c->r + m * h, -4, 4); c->x += c->vx * h; c->z += c->vz * h;
        const float a = c->r * h, ns = fs + fc * a, nc = fc - fs * a, e = 1.5f - 0.5f * (ns * ns + nc * nc); c->fs = ns * e; c->fc = nc * e; c->long_a += (lf + lr - c->long_a) * 0.12f; sa += as; la += af;
    }
    const float vf = c->vx * c->fs + c->vz * c->fc, vs = c->vx * c->fc - c->vz * c->fs; c->fwd = vf; c->v = root(vf * vf + vs * vs); c->side_a = sa / SUB; c->rear_x = rx; (void)la;
    c->slip = c->v > 2.5f ? angle_of(-vs, vf) : c->slip * 0.8f;
    { const float w = vf * DT * ROUND, over = 0.10f + fabs1(w) * 0.25f; c->rate_f = lock_f == SUB ? 0 : spin_f == SUB ? w + over : w; c->rate_r = lock_r == SUB ? 0 : spin_r == SUB || (gas && rx > 1.5f) ? w + over : w; c->turn_f = part_of(c->turn_f + c->rate_f); c->turn_r = part_of(c->turn_r + c->rate_r); }
    if (t->burst > 0) { if (fabs1(c->slip) > 0.26f && c->v > 14) { if (c->charge <= 0) c->slide_v = c->v; c->charge = fmin1(1, c->charge + DT / 1.6f); } else if (fabs1(c->slip) < 0.10f && c->charge > 0) { if (c->charge > 0.35f && k->gas) c->burst_t = 0.35f + 0.55f * c->charge; c->charge = 0; } }
    c->boost += ((k->gas && !c->shift ? 0.35f + 0.6f * c->rpm : 0.05f) - c->boost) * 0.15f; if (c->wall_t) c->wall_t--;
    gearbox(c, k, t);
}
