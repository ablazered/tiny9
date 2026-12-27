enum { DUCK_FULL = 1 << 16, DUCK_MOST = DUCK_FULL / 4 * 3, DUCK_IN = 224, DUCK_OUT = 11 };      /* Song level reduction under a jingle. DUCK_IN and DUCK_OUT are steps per sample: 10 ms down, 200 ms up. */
static const struct { uint8_t bpm, n, note[11][2]; } TUNES[TC_JINGLES] = {      /* note: MIDI number, length in sixteenths */
    { 170, 4, { {60, 1}, {64, 1}, {67, 1}, {72, 4} } },                                                                       /* start */
    { 150, 7, { {64, 2}, {67, 2}, {72, 4}, {67, 2}, {72, 2}, {76, 4}, {79, 8} } },                                            /* win */
    { 100, 5, { {55, 4}, {53, 4}, {52, 4}, {50, 4}, {48, 8} } },                                                              /* lose */
    { 170, 11, { {60, 1}, {62, 1}, {64, 1}, {65, 1}, {67, 1}, {69, 1}, {71, 1}, {72, 2}, {76, 1}, {79, 1}, {84, 4} } },       /* level */
    { 220, 2, { {76, 1}, {84, 1} } },                                                                                         /* pickup */
};
static struct {
    voice_t v;
    int tune, at;                          /* Tune index + 1 while a jingle plays, otherwise 0. */
    int left, hold;
    int duck;
} J;

static void jingle_stop(void) { memset(&J, 0, sizeof J); }
static int jingle_playing(void) { return J.tune != 0; }
static int jingle_active(void) { return J.v.phase != PH_OFF; }

void tc_music_jingle(int tune) {
    if (tune < 0 || tune >= TC_JINGLES) return;
    J.tune = tune + 1; J.at = 0; J.left = 0;
}

static int32_t jingle_mix(int32_t song) {
    if (!J.tune && !J.duck && J.v.phase == PH_OFF) return song;
    if (J.tune && --J.left < 0) {
        const int t = J.tune - 1;
        if (J.at >= TUNES[t].n) J.tune = 0;
        else {
            static const uint8_t inst[TC_SFX_BYTES] = { TC_WAVE_SQ50, 70, 0, 0, 0, 0, 1, 0, 255, 0, 5, 0 };
            J.left = TUNES[t].note[J.at][1] * TC_SAMPLE_RATE * 15 / TUNES[t].bpm - 1;
            J.hold = J.left * 92 / 100 - (int)samples(22);
            voice_load(&J.v, inst, 1);
            voice_pitch(&J.v, midi_hz4(TUNES[t].note[J.at++][0]));
        }
    }
    if (J.tune) { if ((J.duck += DUCK_IN) > DUCK_MOST) J.duck = DUCK_MOST; }
    else if ((J.duck -= DUCK_OUT) < 0) J.duck = 0;
    song = song * ((DUCK_FULL - J.duck) >> 8) / 256;
    if (J.v.phase == PH_OFF) return song;
    if (--J.hold == 0) voice_release(&J.v);
    return song + voice_sample(&J.v);
}
