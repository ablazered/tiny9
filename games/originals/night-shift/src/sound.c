enum { CHUNK = 32, PCMN = 1024, KNEE = 7500, MUSIC = 236 };      /* KNEE: above this level, the car sound is scaled to a quarter to leave room for the music. MUSIC: music volume out of 256. */
static short pcm[PCMN]; static short ewave[256], sine[256];
static int g_eng, g_turbo, g_whine, g_wind, g_hit, g_ring, g_pop, g_thump, g_scrape, g_blow, blow_n, beep_t, beep_hz; static float g_rev = 30, g_boost, g_road;
static float eng_hz = 1; static int eng_cut, eng_vol = 15000, eng_pipe = 60, eng_ring, eng_turbo, eng_gear, eng_level; static float turbo_hz = 1;
static void sound_car(int model, int level) {
    static const u8 N[3] = {4, 6, 8}, AT[3][8] = {{0, 64, 128, 192}, {0, 43, 85, 128, 171, 213}, {0, 24, 64, 104, 128, 168, 192, 216}}, AMP[3][8] = {{100, 92, 97, 90}, {100, 84, 96, 80, 98, 86}, {100, 55, 90, 70, 60, 95, 50, 80}}; static const float HZ[3] = {1.28f, 0.74f, 0.46f}, PIPE[3] = {1250, 780, 390}, SHARP[3] = {0.8f, 1.15f, 1.4f}, TURBO[3] = {1.12f, 1, 0.84f};
    static float w[256]; float mean = 0, top = 0; for (int i = 0; i < 256; i++) { float x = 0; for (int k = 0; k < N[model]; k++) { float t = (float)((i - AT[model][k]) & 255) / (model == 2 ? 52 : 60), d = 1; if (t >= 1) continue; for (int q = 0; q < (level ? 6 : 3); q++) d *= 1 - t; x += (float)AMP[model][k] * 0.01f * d; } w[i] = x; mean += x / 256; }
    for (int i = 0; i < 256; i++) top = fmax1(top, fabs1(w[i] - mean)); for (int i = 0; i < 256; i++) ewave[i] = (short)((w[i] - mean) / top * 13000 * SHARP[level]);
    eng_hz = HZ[model] * (level == 2 ? 1.10f : 1); eng_cut = (model == 0 ? 14 : model == 2 ? -14 : 0) + level * 24 - 26; eng_vol = 7600 + level * 700; eng_pipe = (int)(PIPE[model] * 6.2832f / 22050 * 256); eng_ring = level == 0 ? 60 : level == 1 ? 120 : 150; eng_turbo = level == 0 ? 0 : level == 1 ? 1500 : 1900; turbo_hz = TURBO[model]; eng_gear = level == 2 ? 2200 : 0; eng_level = level;
}
static void sound_new(void) { for (int i = 0; i < 256; i++) sine[i] = (short)(16000 * fsin((float)i / 256)); }
#include "tunes.c"
static int nos_t = -1, nos_e = 99, g_squeal, g_wet, g_lock, g_burst, duck; static float squeal_hz = 900;
static void sound_events(void) {
    const Car *c = &K[0]; const int racing = !paused && song_is == song_want && mode != TITLE && mode != FILM_ && mode != CAREER_ && mode != WON_; const float load = c->gas_on ? 1 : 0.45f;
    static float work = 1; work += ((c->shift > 0 || c->nos_on || c->burst_t > 0 || mode == COUNT ? 1 : clampf(c->long_a / 5 - 0.1f, 0, 1)) - work) * 0.08f; const float room = 0.63f + 0.37f * work;
    g_rev = 11 + 58 * c->rpm; g_boost = c->boost; g_road = c->v; g_eng = racing ? (int)((0.40f + 0.60f * c->rpm) * load * (c->shift > 1 ? 0.35f : 1) * room * (float)eng_vol) : 0;
    static float full; if (racing && eng_turbo && ((!c->gas_on && full > 0.55f) || (c->ev_shift && full > 0.6f))) { g_blow = (int)(full * (c->gas_on ? 8000 : 16000)); blow_n = c->gas_on ? 6 : 10; full = 0; } if (c->gas_on) full += (c->boost - full) * 0.2f; else full = 0;
    if (racing && !c->gas_on && eng_level && c->rpm > 0.55f && (hash((u32)tick) & 7) < (u32)eng_level * 2) g_pop = 5000 + 3500 * eng_level;
    g_turbo = racing ? (int)(c->boost * c->boost * room * (float)eng_turbo) : 0; g_whine = racing ? (int)(clampf(c->v / 45, 0, 1) * (c->gas_on ? 1 : 0.6f) * room * (float)eng_gear) : 0; if (racing && c->ev_shift) { g_thump = 9000; g_pop = 7000 + eng_level * 4000; }
    g_scrape = racing && ev_scrape ? (int)(4500 + 8500 * clampf(c->v / 40, 0, 1)) : 0;
    const float slip = fmax1(c->rear_x, fabs1(c->slip) * 7), song = clampf(slip * 1.1f - 0.72f, 0, 1), go = clampf(c->v / 22, 0, 1); const int lock = racing && c->brake_on && c->v > 6 && (c->rate_f == 0 || c->rate_r == 0);
    g_squeal = racing && !lock ? (int)(song * go * 9500) : 0; g_wet = racing ? (int)((song * 0.75f + (lock ? 0.6f : 0)) * go * 9000) : 0; g_lock = lock ? (int)(go * 8000) : 0; squeal_hz += (1180 - 330 * clampf(slip - 0.9f, 0, 1.6f) / 1.6f + c->v * 3 - squeal_hz) * 0.3f;
    const int on = racing && c->nos_on; if (on) { nos_t = nos_t < 0 ? 0 : nos_t + 1; nos_e = 99; } else { if (nos_t > 2) nos_e = 0; else if (nos_e < 99) nos_e++; nos_t = -1; } if (!racing) nos_e = 99;
    duck = on ? imax(0, 96 - nos_t * 8) : 0; g_burst = racing && c->burst_t > 0 && !on ? 3600 : 0;
    g_wind = racing ? (int)(clampf(c->v / 80, 0, 1.3f) * clampf(c->v / 80, 0, 1.3f) * 5200) : 300;
    { const int v = MUSIC - duck; if (v != music_was) music_vol(-1, music_was = v); }
    { const int on = mode == RACE && nr > 1 && (LAPS > 1 ? c->lap >= LAPS - 1 : c->dist > finish() - 1200); if (mode == RACE && on != last_on) music_mute(tune_voices - 1, !(last_on = on)); }
    if (ev_hit) { g_hit = imin(30000, 9000 + ev_hit * 90); g_ring = imin(11000, ev_hit * 55); } if (ev_count) { beep_t = 6; beep_hz = 620; } if (ev_go) { beep_t = 16; beep_hz = 1240; }
}
#define STEP_HZ(f) ((u32)(int)((f) * 194783.0f))
static void sound_fill(void) {
    int room = pcm_free(); if (room > PCMN) room = PCMN; room &= ~(CHUNK - 1);
    static int eng, tur, wind, lp, n1, n2, s1, sq, wet_, lock_, bur, roar, tone, tone2, b1, b2, w1, k1, k2, dk; static int eng_was, eng_now, pipe1, pipe2, whi, scr_, c1, c2, blow, bl1, bl2, bl3, grain; static float rev = 30, spool, road, age = 9, end = 9, sweep_ = 5000; static u32 pe, pe2, pt, pg, pb, ph, pm, pn, pw, pv, p1, p2, p3, pl, nz = 77777; static int seen_t = -1;
    for (int at = 0; at < room; at += CHUNK) {
        const float dt = (float)CHUNK / 22050; eng += (g_eng - eng) / 8; tur += (g_turbo - tur) / 16; wind += (g_wind - wind) / 40; rev += (g_rev - rev) * 0.06f; whi += (g_whine - whi) / 16; scr_ += (g_scrape - scr_) / 8; spool += (g_boost - spool) * 0.012f; road += (g_road - road) * 0.05f; g_hit -= g_hit >> 6; g_ring -= g_ring >> 7; g_pop -= g_pop >> 4; g_thump -= g_thump >> 5; blow += (g_blow - blow) / 3; g_blow -= g_blow >> (blow_n / 2 + 2);
        const float hz = rev * eng_hz; sq += (g_squeal - sq) / 14; wet_ += (g_wet - wet_) / 14; lock_ += (g_lock - lock_) / 8; bur += (g_burst - bur) / 10; dk += (duck - dk) / 4;
        if (nos_t >= 0 && seen_t < 0) { age = 0; end = 9; } if (nos_t < 0 && seen_t >= 0) end = 0; seen_t = nos_t; age += dt; end += dt;
        int to = 0, tw = 0, tl = 0, open_ = 150; float f = 4300, fl = 2150;
        if (nos_t >= 0) {
            const float a = age; to = a < 0.05f ? 15000 : a < 0.30f ? 12500 : 9500; open_ = a < 0.3f ? 230 - (int)(a * 260) : 150;
            if (a < 0.15f) { const float q = a / 0.15f; f = 6400 - 1500 * (1 - (1 - q) * (1 - q)); tw = 9000; } else if (a < 0.34f) { f = 4900 - 900 * (a - 0.15f) / 0.19f; tw = 6500; tl = 5500; fl = 3300 - 900 * (a - 0.15f) / 0.19f; } else { f = 4000 + 420 * fsin(a * 0.9f) + 130 * fsin(a * 5.3f) + 260 * fmin1(1, (a - 0.34f) * 0.5f); tw = 3900; tl = 2000; fl = f * 0.5f; }
        } else if (end < 0.42f) { const float q = end / 0.42f; to = (int)(8500 * (1 - q) * (1 - q)); tw = (int)(5200 * (1 - q)); f = 3900 - 2500 * q; tl = tw / 2; fl = f * 0.5f; open_ = 150 - (int)(100 * q); }
        roar += (to - roar) / (to > roar ? 2 : 5); tone += (tw - tone) / 3; tone2 += (tl - tone2) / 3; sweep_ += (f - sweep_) * 0.6f; const u32 iw = STEP_HZ(sweep_), iv = STEP_HZ(fl);
        static float wa, wb, wc, ta, tb, tc; static int turn; if (++turn % 24 == 0) { const u32 q = hash(nz); ta = (float)(int)(q & 255) - 128; tb = (float)(int)(q >> 8 & 255) - 128; tc = (float)(int)(q >> 16 & 255) - 128; } wa += (ta - wa) * 0.10f; wb += (tb - wb) * 0.13f; wc += (tc - wc) * 0.08f;
        const float sh = (float)(int)(nz >> 26) - 32; const u32 i1 = STEP_HZ(squeal_hz + wa * 0.7f + sh * 0.5f), i2 = STEP_HZ(squeal_hz * 1.09f + wb * 0.9f - sh * 0.7f), i3 = STEP_HZ(squeal_hz * 2.13f + wc * 1.8f + sh), il = STEP_HZ(410 + wa * 0.3f + sh * 0.8f);
        if (g_scrape && (nz >> 28) < 6) grain = 40 + (int)(nz >> 20 & 127); grain -= grain >> 3;
        const float sink = (float)g_hit * (1.0f / 30000); const u32 ie = STEP_HZ(hz), it = STEP_HZ((2600 + 3300 * spool) * turbo_hz), ig = STEP_HZ(1150 + road * 11), ih = STEP_HZ(46 + 80 * sink), im = STEP_HZ(733), in_ = STEP_HZ(1187); const int bopen = 60 + (blow >> 6), cut = imin(250, imax(20, 40 + eng_cut + (int)(rev * 2.6f) + (K[0].gas_on ? 50 : 0))), cut2 = 256 - ((256 - cut) * (256 - cut) >> 8), quiet = 256 - dk; const int bv = beep_t > 0 ? 6000 : 0; const u32 ib = (u32)beep_hz * 194783u;
        for (int j = 0; j < CHUNK; j++) {
            nz = nz * 1664525u + 1013904223u; const int r = (int)nz >> 17;
            int m; if (j & 1) m = eng_was = eng_now; else { pe += ie * 2; pe2 += (ie + (ie >> 7)) * 2; const int e = ewave[pe >> 24] + (ewave[pe2 >> 24] * 3 >> 2) + (r >> 3); lp += (e - lp) * cut2 >> 8; s1 += (lp - s1) * 15 >> 4; pipe1 += pipe2 * eng_pipe >> 7; pipe2 += (s1 - pipe1 - (pipe2 >> 1)) * eng_pipe >> 7; eng_now = ((s1 + (pipe2 * eng_ring >> 7)) * eng >> 14) * quiet >> 8; m = (eng_was + eng_now) >> 1; }
            pt += it; m += sine[pt >> 24] * tur >> 14; if (whi > 30) { pg += ig; m += (sine[pg >> 24] + (sine[pg * 2 >> 24] >> 1)) * whi >> 14; }
            n1 += (r - n1) >> 1; n2 += (r - n2) >> 4; const int hp = r - n1;
            m += (n2 * wind >> 12) + (n1 * g_pop >> 15) + (hp * bur >> 14);
            if (g_hit > 200) { c1 += (r - c1) * 90 >> 8; c2 += (c1 - c2) >> 5; m += ((c1 - c2) * g_hit >> 13) + (sine[ph >> 24] * g_hit >> 14); }
            if (g_ring > 100) { pm += im; pn += in_; m += (sine[pm >> 24] + sine[pn >> 24] + (sine[(pm + pn) * 2 >> 24] >> 1)) * g_ring >> 15; }
            if (scr_ > 30) { bl1 += bl2 * 160 >> 8; bl2 += (r - bl1 - (bl2 >> 2)) * 160 >> 8; m += (bl2 * (30 + grain) >> 7) * scr_ >> 15; }
            if (blow > 40) { bl3 += (r - bl3) * bopen >> 8; m += (r - n2 - (bl3 >> 1)) * blow >> 15; }
            if (roar > 20 || tone > 20) { b1 += (r - b1) * open_ >> 8; b2 += (b1 - b2) >> 4; pw += iw; pv += iv; m += ((b1 - b2) * roar >> 14) + (sine[pw >> 24] * tone >> 15) + (sine[pv >> 24] * tone2 >> 15); }
            if (sq > 30) { p1 += i1; p2 += i2; p3 += i3; const int v = sine[p1 >> 24] + sine[p2 >> 24] + (sine[p3 >> 24] >> 1); m += ((v * (24 + (n2 >> 8 & 15)) >> 5) * sq >> 15); }
            if (wet_ > 30) { w1 += (hp - w1) >> 1; m += w1 * wet_ >> 14; }
            if (lock_ > 30) { k1 += (r - k1) >> 3; k2 += (k1 - k2) >> 4; pl += il; m += ((k1 - k2) * 2 + (sine[pl >> 24] >> 2)) * lock_ >> 14; }
            ph += ih; if (g_thump > 100) m += sine[ph * 2 >> 24] * g_thump >> 15;
            pb += ib; if (bv) m += (pb >> 31 ? bv : -bv) >> 1;
            m = m * 5 >> 3; if (m > KNEE) m = KNEE + ((m - KNEE) >> 2); else if (m < -KNEE) m = -KNEE + ((m + KNEE) >> 2); pcm[at + j] = (short)(m > 32000 ? 32000 : m < -32000 ? -32000 : m);
        }
    }
    if (room > 0) pcm_push(pcm, room * 2);
}
