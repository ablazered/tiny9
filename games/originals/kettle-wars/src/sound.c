typedef struct { u32 ph, inc; int slide, amp, dec; } Voice;          /* amp: in 1/65536. dec: the fraction of amp left after 32 samples, in 1/65536. */
enum { NV = 14, CHUNK = 32 };
static Voice voice[NV];
static short sine[256], pcm[1024];
static int vi, n_lo, n_lo2, n_mid, g_boil, g_jet, g_splash, g_earth, g_wh[2], wh_ph[2], wh_ph2[2], cut_boil, tune_t, tune_who;
#define HZ(f) ((u32)((f) * 194783.0f))              /* 2^32 / 22050 */
static void ping(float hz, float slide, float amp, float ms) {       /* slide: in Hz per second */
    Voice *v = &voice[vi]; vi = (vi + 1) % NV;
    v->ph = 0; v->inc = HZ(hz); v->slide = (int)(slide * 194783.0f * CHUNK / 22050); v->amp = (int)(amp * 65536);
    float n = ms * 0.689f; v->dec = (int)(65536 * (1 - 2.3f / (n < 3 ? 3 : n)));
}
static void sound_new(void) { for (int i = 0; i < 256; i++) sine[i] = (short)(32000 * fsin((float)i / 256)); }
static void clank(int id, float a) { static const float P[6] = {1, 1.24f, 0.9f, 1.7f, 0.72f, 1.45f}; float b = P[K[id].look]; ping(410 * b, -30, 0.30f * a, 260); ping(1130 * b, 0, 0.20f * a, 180); ping(1890 * b, 0, 0.13f * a, 110); ping(3020 * b, 0, 0.08f * a, 60); }
static void sound_events(void) {
    float boil = 0, over[2];
    for (int i = 0; i < 2; i++) {
        Kettle *k = &K[i];
        float q = k->state == BOIL ? k->charge : 0; over[i] = k->state == BOIL && !k->ko ? (float)k->over / WHISTLE : 0;
        if (q > boil) boil = q;
        if (q > 0 && rf() < 0.12f + q * 0.7f) ping(180 + 260 * rf() + 420 * q, 2200 + 3000 * q, 0.07f + 0.10f * q * rf(), 26);
        static float was[2]; if (was[i] > 0.8f && k->lid <= 0.01f && !k->ko) { ping(2350 + 300 * (float)i + 200 * rf(), 0, 0.07f, 34); ping(3730 + 260 * rf(), 0, 0.05f, 22); } was[i] = k->lid;
        g_wh[i] = (int)(over[i] * 9000);
    }
    g_boil = (int)(boil * boil * 15000 + boil * 5000); cut_boil = 900 + (int)(boil * 9000);
    int jet = K[0].state == POUR || K[1].state == POUR; g_jet = jet ? 15000 : g_jet * 3 / 4;
    int s = splash_ev * 330; if (s > 15000) s = 15000; g_splash = s > g_splash ? s : g_splash * 13 / 16;
    s = (int)(dig_ev * 1300); if (s > 14000) s = 14000; g_earth = s > g_earth ? s : g_earth * 3 / 4;
    if (dig_ev > 2 && (ru() & 256)) ping(105 + 40 * rf(), -500, 0.30f, 90);
    if (splash_ev > 6 && one_in(3)) ping(500 + 700 * rf(), 1500, 0.06f, 30);
    if (ev_gulp > 2 && tick % 3 == 0) ping(240 + 160 * rf(), 1400, 0.22f, 60);
    if (ev_spit) { ping(210, 1700, 0.35f, 70); ping(90, -200, 0.4f, 90); }
    if (ev_burst) { ping(160, -700, 0.6f, 220); clank(0, 0.7f); g_splash = 16000; }
    static int hit_t; if (hit_t) hit_t--;
    if (ev_clank && !hit_t) { clank(K[1].hurt > K[0].hurt, 0.55f); hit_t = 5; }
    if (ev_lid) { ping(1500 + 500 * rf(), 0, 0.16f, 130); ping(2700 + 300 * rf(), 0, 0.1f, 90); }
    if (ev_crack) { if (ev_crack > 2) ping(140 + 60 * rf(), -300, 0.3f, 50); ping(700 + 500 * rf(), -4000, 0.16f, 18); dig_ev += 2; }
    for (int i = 0; i < 2; i++) if ((K[i].drown > 0 || (K[i].ko == DROWNED && K[i].ko_t < 80)) && one_in(4)) ping(130 + 170 * rf(), 900, 0.22f, 90);
    if (ev_ko) { clank(0, 1.2f); if (ev_ko == DROWNED) for (int i = 0; i < 5; i++) ping(120 + 50 * (float)i, 500, 0.2f, 300); }
    for (int i = 0; i < 2; i++) if (K[i].ko && K[i].ko_t == 45 && !K[!i].ko) { tune_t = 1; tune_who = !i; }
    if (tune_t) {
        static const u8 at[4] = {1, 7, 13, 19}; static const float hz[4] = {1175, 1480, 1760, 2349};
        for (int i = 0; i < 4; i++) if (tune_t == at[i]) { float b = tune_who ? 1.12f : 1; ping(hz[i] * b, 200, 0.22f, i == 3 ? 420 : 120); ping(hz[i] * b * 2, 0, 0.05f, 100); }
        if (++tune_t > 24) tune_t = 0;
    }
    ev_gulp = ev_spit = ev_burst = ev_clank = ev_ko = ev_lid = ev_crack = 0; splash_ev = 0; dig_ev = 0;
}
static void sound_fill(void) {
    int room = pcm_free(); if (room > 1024) room = 1024;
    room &= ~(CHUNK - 1);
    static int boil, jet, spl, ear, wh[2]; static u32 nz = 77777;
    for (int at = 0; at < room; at += CHUNK) {
        boil += (g_boil - boil) / 12; jet += (g_jet - jet) / 6; spl += (g_splash - spl) / 4; ear += (g_earth - ear) / 4;
        int mix[CHUNK];
        for (int j = 0; j < CHUNK; j++) {
            nz = nz * 1664525u + 1013904223u; int r = (int)nz >> 17;
            n_lo += (r - n_lo) * (cut_boil >> 5) >> 9; n_lo2 += (r - n_lo2) >> 5; n_mid += (r - n_mid) >> 1;
            mix[j] = (n_lo * boil >> 14) + ((r - n_mid) * jet >> 15) + ((n_mid - n_lo2) * spl >> 15) + (n_lo2 * ear >> 12);
        }
        for (int i = 0; i < 2; i++) {
            wh[i] += (g_wh[i] - wh[i]) / 8;
            if (wh[i] < 40) continue;
            u32 a = HZ(1500 + 140 * i) + (u32)wh[i] * 19000u, p = (u32)wh_ph[i], p2 = (u32)wh_ph2[i];
            for (int j = 0; j < CHUNK; j++) { p += a; p2 += a + a / 90; mix[j] += (sine[p >> 24] + sine[p2 >> 24]) / 2 * wh[i] >> 15; }
            wh_ph[i] = (int)p; wh_ph2[i] = (int)p2;
        }
        for (int i = 0; i < NV; i++) {
            Voice *v = &voice[i]; if (v->amp < 120) continue;
            int amp = v->amp >> 2; u32 p = v->ph, a = v->inc;
            for (int j = 0; j < CHUNK; j++) { p += a; mix[j] += sine[p >> 24] * amp >> 14; }
            v->ph = p; v->inc = (u32)((int)a + v->slide); v->amp = (int)((long long)v->amp * v->dec >> 16);
        }
        for (int j = 0; j < CHUNK; j++) { int m = mix[j]; m = m > 30000 ? 30000 : m < -30000 ? -30000 : m; pcm[at + j] = (short)m; }
    }
    if (room > 0) pcm_push(pcm, room * 2);
}
