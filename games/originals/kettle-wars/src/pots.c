/* The kettles. In local units, (0, 0) is the middle of the base, u points to the spout and v points up. */
enum { M_CALM, M_ANGRY, M_WORRY, M_TIRED, M_HAPPY, M_SHUT, M_DEAD, M_WIDE, M_GULP };
static float ks, kc, bx0, by0, Z, F;                /* sine and cosine, the place of the base in pixels, pixels in a unit, side of the spout */
static void loc(float u, float v, float *x, float *y) { u *= F * Z; v *= Z; *x = bx0 + u * kc + v * ks; *y = by0 + u * ks - v * kc; }
static void seg(float x0, float y0, float x1, float y1, float w0, float w1, float e, int ink) {      /* A tapered bar. w0 and w1 are the half widths at the two ends. e is an extra half width in pixels. */
    float dx = x1 - x0, dy = y1 - y0, n = 1 / root(dx * dx + dy * dy + 0.0001f), p[8]; dx *= n; dy *= n; w0 += e / Z; w1 += e / Z;
    loc(x0 - dy * w0, y0 + dx * w0, p, p + 1); loc(x1 - dy * w1, y1 + dx * w1, p + 2, p + 3);
    loc(x1 + dy * w1, y1 - dx * w1, p + 4, p + 5); loc(x0 + dy * w0, y0 - dx * w0, p + 6, p + 7);
    quad(p, ink);
}
static void ball(float u, float v, float r, float e, int ink) { float x, y; loc(u, v, &x, &y); disc(x, y, r * Z + e, ink); }
static void oval_(float u, float v, float rx, float ry, float e, int ink) { float x, y; loc(u, v, &x, &y); ell(x, y, rx * Z + e, ry * Z + e, ks, kc, ink); }
static void arc_(float u, float v, float rx, float ry, float a0, float a1, float w, float e, int ink) {
    float x = u + rx * fcos(a0), y = v + ry * fsin(a0); int n = 10;
    for (int i = 1; i <= n; i++) { float a = a0 + (a1 - a0) * (float)i / (float)n, x1 = u + rx * fcos(a), y1 = v + ry * fsin(a); seg(x, y, x1, y1, w, w, e, ink); if (w * Z + e > 1.5f) ball(x1, y1, w, e, ink); x = x1; y = y1; }
}
/* u and v are in 1/256 of a unit. */
static void belly(int look, float v0, float rx, float ry, float from, float to) {
    float x, y, l, r, fl, fr, fx, fy; loc(6.2f, 10.8f, &fx, &fy); ell_set(fx, fy, 12.4f * Z, 9.4f * Z, ks, kc);
    static short face[128][2]; loc(0, v0, &x, &y);
    const int top = flo(y - (ry + 8) * Z), lo = (int)(from * 256), hi = (int)(to * 256);
    for (int j = 0; j < 128; j++) if (ell_row(top + j, &fl, &fr)) { face[j][0] = (short)(flo(fl) + 2); face[j][1] = (short)(flo(fr) - 2); } else face[j][0] = 32000, face[j][1] = 0;
    ell_set(x, y, rx * Z - 1.6f, ry * Z - 1.6f, ks, kc);
    const float iz = 256 / Z; const int du = (int)(kc * iz * F), dv = (int)(ks * iz), o = 256 * 60;
    for (int j = flo(y - eh), j1 = flo(y + eh); j <= j1; j++) {
        if (j < 0 || j >= PH || j < top || j - top > 127 || !ell_row(j, &l, &r)) continue;
        int a = flo(l + 0.5f), b = flo(r - 0.5f); const int f0 = face[j - top][0], f1 = face[j - top][1]; if (a < 0) a = 0;
        if (b >= PW) b = PW - 1;
        float dx = (float)a + 0.5f - x, dy = (float)j + 0.5f - y;
        int u = (int)((dx * kc + dy * ks) * iz * F) + o, v = (int)((dx * ks - dy * kc) * iz) + (int)(v0 * 256) + o;
        u8 *row = cv + j * PB;
        for (int i = a; i <= b; i++, u += du, v += dv) {
            if (i >= f0 && i < f1) { u += du * (f1 - i - 1); v += dv * (f1 - i - 1); i = f1 - 1; continue; }
            const int U = u - o, V = v - o; int on;
            if (V < lo || V > hi) continue;
            switch (look) {
            case L_CHECK: on = (u / 1280 + v / 1280) & 1; break;
            case L_DIGGER: on = (u + v) >> 10 & 1; break;
            case L_CHINA: { int p = u % 1792 - 896, q = (v + (u / 1792 & 1) * 896) % 1792 - 896; on = p * p + q * q < 330 * 330; } break;
            case L_IRON: { int p = u % 1100 - 550, q = (v + (u / 1100 & 1) * 550) % 1100 - 550; on = p * p + q * q < 190 * 190; } break;
            default: { int m = U * (330 - (V - 3000) * (V - 3000) / 60000); m = (m < 0 ? -m : m) / 256; on = (m / 700) & 1; } break;
            }
            if (on) { if (look == L_IRON) row[i >> 3] &= (u8)~(128 >> (i & 7)); else row[i >> 3] |= (u8)(128 >> (i & 7)); }
        }
    }
}
static void part_disc(float cx, float cy, float r, float ox, float oy, float A, float B, float D, int ink) {
    for (int y = flo(cy - r + 0.5f), y1 = flo(cy + r - 0.5f); y <= y1; y++) {
        float d = (float)y + 0.5f - cy, w = r * r - d * d, l, h, e; if (w <= 0) continue;
        w = root(w); l = cx - w; h = cx + w; e = B * ((float)y + 0.5f - oy) + D;
        if (A > 0.001f) { float x = ox - e / A; if (x < h) h = x; } else if (A < -0.001f) { float x = ox - e / A; if (x > l) l = x; } else if (e > 0) continue;
        if (h > l) run(y, l, h, ink);
    }
}
static void eye(float eu, float ev, float r, int mood, int dark, float pu, float pv, int inner, int blink) {
    const int fg = !dark; const float in = inner ? -1.0f : 1.0f;
    if (mood == M_DEAD) { float q = r * 0.62f; seg(eu - q, ev - q, eu + q, ev + q, 0.65f, 0.65f, 0, fg); seg(eu - q, ev + q, eu + q, ev - q, 0.65f, 0.65f, 0, fg); return; }
    if (mood == M_SHUT) { float q = r * 0.7f, m = eu + in * r * 0.55f, n = eu - in * r * 0.45f; seg(n, ev + q, m, ev, 0.65f, 0.65f, 0, fg); seg(n, ev - q, m, ev, 0.65f, 0.65f, 0, fg); return; }
    if (mood == M_HAPPY) { arc_(eu, ev - 1, r * 0.8f, r * 0.85f, 0.02f, 0.48f, 0.8f, 0, fg); return; }
    float cx, cy; loc(eu, ev, &cx, &cy); r *= Z;
    const float a = blink ? -0.4f * r : mood == M_ANGRY ? r * 0.35f : mood == M_WORRY ? r * 0.6f : mood == M_TIRED ? r * 0.05f : r * 3, b = blink ? 0 : in * (mood == M_ANGRY ? -0.5f : mood == M_WORRY ? 0.45f : 0);
    const float A = ks - b * kc * F, B = -kc - b * ks * F;
    if (fg) disc(cx, cy, r + 1.3f, 1);
    disc(cx, cy, r, dark);
    part_disc(cx, cy, r, cx, cy, A, B, -a - 1.6f, 1); part_disc(cx, cy, r, cx, cy, A, B, -a, 0);
    const float pr = r * (mood == M_WIDE || mood == M_GULP ? 0.27f : 0.52f), px = cx + (pu * kc * F + pv * ks) * r, py = cy + (pu * ks * F - pv * kc) * r;
    part_disc(px, py, pr, cx, cy, A, B, -a, 1);
    if (r > 5) part_disc(px - r * 0.2f, py - r * 0.2f, r * 0.17f, cx, cy, A, B, -a, 0);
}
static void mouth(int mood, int dark) {
    const float u = 6.4f, v = 4.4f; const int fg = !dark;
    switch (mood) {
    case M_ANGRY: seg(u - 4.6f, v, u + 4.6f, v, 1.9f, 1.9f, 1, fg); seg(u - 4.2f, v, u + 4.2f, v, 1.5f, 1.5f, 0, !fg); seg(u - 4.2f, v, u + 4.2f, v, 0.3f, 0.3f, 0, fg); for (int i = -1; i < 2; i++) seg(u + (float)i * 2.2f, v - 1.6f, u + (float)i * 2.2f, v + 1.6f, 0.25f, 0.25f, 0.1f, fg); break;
    case M_HAPPY: oval_(u, v + 1.4f, 5, 4.4f, 0, fg); seg(u - 5.6f, v + 3.7f, u + 5.6f, v + 3.7f, 2.2f, 2.2f, 0, !fg); oval_(u + 0.6f, v - 1.6f, 2.2f, 1, 0, !fg); break;
    case M_WIDE: oval_(u, v, 2, 2.5f, 0, fg); break;
    case M_GULP: ball(u, v, 2.3f, 0.6f, fg); ball(u, v, 1.5f, 0, !fg); arc_(u, v, 5.6f, 3.4f, -0.12f, 0.12f, 0.25f, 0.3f, fg); arc_(u, v, 5.6f, 3.4f, 0.38f, 0.62f, 0.25f, 0.3f, fg); break;
    case M_WORRY: for (int i = 0; i < 4; i++) seg(u - 4 + (float)i * 2, v + (i & 1 ? 0.8f : -0.8f), u - 2 + (float)i * 2, v + (i & 1 ? -0.8f : 0.8f), 0.4f, 0.4f, 0.3f, fg); break;
    case M_SHUT: oval_(u, v, 3, 1.6f, 0, fg); break;
    case M_TIRED: seg(u - 2.4f, v - 0.4f, u + 2.6f, v + 0.2f, 0.4f, 0.4f, 0.3f, fg); break;
    case M_DEAD: seg(u - 3.4f, v, u + 3.4f, v, 0.4f, 0.4f, 0.3f, fg); oval_(u + 1.8f, v - 1.8f, 1.5f, 2.1f, 0.6f, fg); oval_(u + 1.8f, v - 1.6f, 1.5f, 1.9f, -0.5f, !fg); break;
    default: arc_(u, v + 2.4f, 3.4f, 2.6f, 0.60f, 0.90f, 0.4f, 0.2f, fg);
    }
}
static void lid(int look, float v, float e, int ink) {
    float k = look == L_CHINA ? 1.25f : 1;
    if (look == L_CHINA) oval_(0, v + 1, 9.5f, 5.2f, e, ink); else if (look == L_DIGGER) oval_(0, v + 0.8f, 10.5f, 6, e, ink); else oval_(0, v, 10, 3.7f, e, ink);
    if (look == L_DIGGER) { seg(-12.5f, v - 0.8f, 13.5f, v - 0.8f, 1.1f, 1.1f, e, ink); ball(5, v + 5, 2.7f, e, ink); }
    else if (look == L_KING) { for (int i = -1; i < 2; i++) { seg((float)i * 4.4f, v + 2, (float)i * 6, v + 10 - fabs1((float)i) * 1.5f, 2.4f, 0.4f, e, ink); ball((float)i * 6, v + 10.5f - fabs1((float)i) * 1.5f, 1, e, ink); } seg(-6.5f, v + 3, 6.5f, v + 3, 1.7f, 1.7f, e, ink); }
    else ball(0, v + (look == L_CHINA ? 7.4f : 4.8f), 2.2f * k, e, ink);
}
static void lid_light(int look, float v) {
    switch (look) {
    case L_BLACK: seg(-6, v + 1.6f, 1, v + 2.2f, 0.3f, 0.3f, 0.2f, 0); break;
    case L_IRON: seg(-7, v, 7, v, 0.3f, 0.3f, 0.2f, 0); break;
    case L_DIGGER: oval_(0, v + 1, 9.3f, 4.8f, 0, 0); ball(5, v + 5, 1.7f, 0, 0); seg(-10, v - 0.8f, 11, v - 0.8f, 1.1f, 1.1f, 0, 1); break;
    case L_CHINA: oval_(0, v + 1, 8.6f, 4.3f, 0, 0); ball(-3, v + 2, 1, 0, 1); ball(3.4f, v + 2, 1, 0, 1); break;
    case L_KING: oval_(0, v - 0.2f, 9, 2.6f, 0, 0); break;
    default: oval_(0, v, 9.1f, 2.8f, 0, 0);
    }
}
static void draw_lid(const Kettle *k) {
    if (!k->off) return;
    ks = fsin(RAD(k->la)); kc = fcos(RAD(k->la)); Z = 2 * k->s; F = (float)k->f; bx0 = PX(k->lx); by0 = PY(k->ly);
    lid(k->look, 0, 2, 0); lid(k->look, 0, 0, 1); lid_light(k->look, 0);
}
static void draw_kettle(const Kettle *k, const Kettle *o) {
    const int look = k->look, dark = look == L_BLACK || look == L_IRON; const float q = k->state == BOIL ? k->charge : 0;
    float an = RAD(k->a), sh = k->shake + (q > 0.3f ? (q - 0.3f) * 1.3f : 0) + (k->over && k->state == BOIL ? 1.2f : 0), hop = 0;
    if (o->ko && !k->ko) { float a = (float)(o->ko_t % 11) / 11; hop = a * (1 - a) * 14; an += 0.012f * fsin((float)o->ko_t / 22); }
    ks = fsin(an); kc = fcos(an); Z = 2 * k->s; F = (float)k->f; bx0 = PX(k->x) + (tick & 1 ? sh : -sh); by0 = PY(k->y) - hop;
    const float w = 1 + 0.10f * q * q + 0.12f * k->extra / EXTRA + (k->state == POUR ? -0.05f : 0), rx = RX * w, ry = RY * (k->state == POUR ? 0.94f : 1 + 0.05f * q), cy = CY, top = cy + ry, lift = k->lid / k->s;
    const float ca = fcos(k->aim), sa = fsin(k->aim), px = 11, py = 8, tx = 13 + 19 * ca, ty = 8 + 19 * sa, lowx = 19.2f * (2 - w), lowy = 7.2f;
    for (int g = 1; g >= 0; g--) {
        float e = g ? 2.2f : 0; int ink = !g;
        if (look == L_CHINA) arc_(-17, cy + 1, 8.5f, 9, 0.20f, 0.80f, 1.6f, e, ink);
        else if (look == L_KING) { arc_(-19, cy + 2, 5, 5, 0.15f, 0.85f, 1.3f, e, ink); arc_(0, top - 1, 14, 9, 0.02f, 0.48f, 1.4f, e, ink); }
        else if (look == L_IRON) { arc_(0, top - 4, 16, 16, 0.03f, 0.47f, 1.5f, e, ink); arc_(0, top - 4, 16, 16, 0.15f, 0.35f, 2.6f, e, ink); }
        else if (look == L_DIGGER) { seg(-13.5f, top - 4, -11, top + 10, 1.6f, 1.6f, e, ink); seg(13.5f, top - 4, 11, top + 10, 1.6f, 1.6f, e, ink); seg(-12, top + 10.5f, 12, top + 10.5f, 2.2f, 2.2f, e, ink); }
        else arc_(0, top - 3, 15, 15, 0.045f, 0.455f, 1.7f, e, ink);
        seg(px, py, tx + ca * e / Z, ty + sa * e / Z, 5.6f, 2.7f, e, ink);
        seg(tx - ca * 1.2f, ty - sa * 1.2f, tx + ca * (0.6f + e / Z), ty + sa * (0.6f + e / Z), 3.5f, 3.5f, e, ink);
        oval_(0, cy, rx, ry, e, ink); oval_(0, lowy, lowx, 7, e, ink);
        seg(-13, 1, 13, 1, 1.2f, 1.2f, e, ink);
        if (!k->off) lid(look, top - 1 + lift, e, ink);
    }
    if (lift > 1.5f || k->off) { oval_(0, top - 1.3f, 8.4f, 1.9f, 0, 0); oval_(0, top - 1.6f, 6.4f, 0.8f, 0, 1); }
    if (!dark) {
        seg(px, py, tx - ca * 1.8f, ty - sa * 1.8f, 5.6f, 2.7f, -1.6f, 0); seg(tx - ca * 0.8f, ty - sa * 0.8f, tx + ca * 0.1f, ty + sa * 0.1f, 3.5f, 3.5f, -1.4f, 0);
        oval_(0, lowy, lowx, 7, -1.6f, 0); oval_(0, cy, rx, ry, -1.6f, 0);
        belly(look, lowy, lowx, 7, -99, lowy + 1); belly(look, cy, rx, ry, lowy, 99);
        oval_(6.2f, 10.8f, 12.4f, 9.4f, 0, 0);
        if (look == L_CHINA) for (int i = 1; i < 4; i++) { float t = (float)i / 4; ball(px + (tx - px) * t, py + (ty - py) * t, 0.8f, 0, 1); }
        if (look == L_DIGGER || look == L_KING) for (int i = 1; i < 3; i++) { float t = 0.3f + 0.25f * (float)i; float mx = px + (tx - px) * t, my = py + (ty - py) * t; seg(mx - sa * 3, my + ca * 3, mx + sa * 3, my - ca * 3, 0.7f, 0.7f, 0, 1); }
    } else {
        if (look == L_IRON) { belly(look, lowy, lowx, 7, -99, lowy + 1); belly(look, cy, rx, ry, lowy, 99); oval_(6.2f, 10.8f, 12.4f, 9.4f, 0, 1); }
        else { arc_(0, cy, rx - 2.6f, ry - 2.4f, 0.32f, 0.44f, 0.55f, 0.2f, 0); arc_(0, cy, rx - 2.6f, ry - 2.4f, 0.27f, 0.29f, 0.55f, 0.2f, 0); arc_(0, lowy, lowx - 2.2f, 5, 0.56f, 0.66f, 0.3f, 0.2f, 0); }
        seg(px + 7 * ca - sa * 2, py + 7 * sa + ca * 2, tx - 3 * ca - sa * 1.2f, ty - 3 * sa + ca * 1.2f, 0.45f, 0.45f, 0.2f, 0);
        seg(tx - ca * 1.6f - sa * 3, ty - sa * 1.6f + ca * 3, tx - ca * 1.6f + sa * 3, ty - sa * 1.6f - ca * 3, 0.25f, 0.25f, 0.2f, 0);
    }
    if (!k->off) lid_light(look, top - 1 + lift);
    float ex, ey, best = 5000, wx = o->x, wy = o->y - 10; int fear = 0; loc(6, 14, &ex, &ey); ex = ex / 2 + 1; ey /= 2;
    for (int i = 0; i < np && !o->ko; i++) { const Part *p = &part[i]; if (p->mass < 2 || p->kind != WATER || (p->x - ex) * p->vx > 0) continue; float dx = p->x - ex, dy = p->y - ey, d = dx * dx + dy * dy; if (d < best && d > 120) { best = d; wx = p->x; wy = p->y; fear = 1; } }
    float dx = wx - ex, dy = wy - ey, n = 0.42f / root(dx * dx + dy * dy + 1); dx *= n; dy *= n;
    int mood = k->ko ? (k->ko == DROWNED && k->ko_t < 26 ? M_GULP : M_DEAD) : o->ko ? M_HAPPY : k->hurt > 0 ? M_SHUT : k->drown > 0 ? M_GULP : k->state == BOIL ? (k->over > 6 ? M_WIDE : M_ANGRY) : k->state == POUR ? M_ANGRY : k->grip < LOOSE || fabs1(k->a) > 0.5f ? M_WIDE : fear ? M_WORRY : k->state == EMPTY ? M_TIRED : k->smirk > 0 ? M_HAPPY : M_CALM;
    float u = (dx * kc + dy * ks) * F, v = dx * ks - dy * kc; int bl = k->blink && mood < M_HAPPY;
    if (mood == M_CALM && look == L_CHINA) mood = M_TIRED;
    eye(0.2f, 14.2f, 5.3f, mood, dark, u, v, 0, bl);
    if (look == L_IRON) { seg(-9, 21, 17, 13.5f, 0.5f, 0.5f, 0.3f, 0); ball(11.6f, 14.2f, 5, 0, 0); ball(11.6f, 14.2f, 5, -1.6f, 1); }
    else eye(11.6f, 14.2f, 5.3f, mood, dark, u, v, 1, bl);
    mouth(mood == M_TIRED && look == L_CHINA && k->state != EMPTY ? M_CALM : mood, dark);
    if (look == L_DIGGER && mood != M_ANGRY) for (int g = 1; g >= 0; g--) for (int i = -1; i < 2; i += 2) seg(6.2f + (float)i, 7.3f, 6.2f + (float)i * 6.2f, 6 + (mood == M_HAPPY ? 1.5f : -0.4f), 1.6f, 0.4f, g ? 1.2f : 0, !g);
    if (mood == M_WORRY || mood == M_WIDE) for (int i = 0; i < 3; i++) {
        float t = (float)((tick * 2 + i * 9) % 27) / 27, su = -9 - 12 * t + (float)i * 3, sv = 27 + 9 * t - 12 * t * t + (float)i * 2, x, y; loc(su, sv, &x, &y); disc(x, y, 2.6f, 1); disc(x, y, 1.4f, 0); dot(flo(x), flo(y) - 3, 1);
    }
    if (k->drown > 0 || (k->ko == DROWNED && k->ko_t < 80)) for (int i = 0; i < 4; i++) {
        int t = (tick * 2 + i * 17) % 52; float x, y; loc(8, 6, &x, &y); x += (float)(i * 7 % 11) - 5 + 2 * fsin((float)(t + i * 9) / 20); y -= (float)t;
        int cx = flo(x / 2) + 1, cy_ = flo(y / 2); if (cx < 1 || cx > GW || cy_ < 1 || cy_ >= GH || T(cx, cy_) == AIR) continue;
        float r = 1.6f + (float)(i % 3) + (float)t / 26; disc(x, y, r + 1.2f, 1); disc(x, y, r, 0);
    }
}
