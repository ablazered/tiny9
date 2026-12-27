/* Tests of songs that name the shared instruments. The fixtures come from tests/test_instruments.py. */
#include <stdio.h>
#include <stdlib.h>
#include "test.h"
#include "arena.h"
#include "expand.h"
#include "run.h"
#include "store.h"

int test_failures;
#define D "build/instruments/"
static uint8_t *set, *songs, *copy;
static uint32_t set_len, songs_len;
static int no_set;

static uint8_t *slurp(const char *path, uint32_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) { printf("FAIL cannot open %s\n", path); exit(1); }
    fseek(f, 0, SEEK_END); *n = (uint32_t)ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(*n);
    if (fread(b, 1, *n, f) != *n) exit(1);
    fclose(f);
    return b;
}
const char *tc_program_id(void) { return "wprog"; }
void tc_host_store_list(tc_store_item_fn item) { item("songs", TC_STORE_USER, songs, songs_len < TC_STORE_LIST_HDR_MAX ? songs_len : TC_STORE_LIST_HDR_MAX, songs_len); }
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) { (void)key; (void)buf; (void)cap; return -1; }
int32_t tc_host_store_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len) {
    const int is_set = !strcmp(key, TC_STORE_INSTRUMENTS);
    const uint8_t *d = is_set ? copy : songs;
    const uint32_t n = is_set ? set_len : songs_len;
    if ((is_set && no_set) || (!is_set && strcmp(key, "songs")) || off > n || len > n - off) return -1;
    memcpy(buf, d + off, len);
    return (int32_t)len;
}
int tc_host_store_put(const char *k, const uint8_t *b, uint32_t n) { (void)k; (void)b; (void)n; return -1; }
int tc_host_store_delete(const char *k) { (void)k; return -1; }
uint32_t tc_host_store_free(void) { return 0; }
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

enum { SAMPLES = 8 * TC_SAMPLE_RATE };
static int16_t want[SAMPLES], got[SAMPLES];
static char err[200];
static int play(const uint8_t *song, uint32_t n, int16_t *pcm) {
    const int r = tc_music_module(song, (int)n, 0);
    memset(err, 0, sizeof err);
    tc_music_error((uint8_t *)err, sizeof err - 1);
    tc_audio_render(pcm, SAMPLES);
    tc_music_stop(0);
    return r;
}
static int same(void) { return !memcmp(want, got, sizeof want); }
static const uint8_t *blob(const char *name, uint32_t *n) {
    const uint8_t *p = NULL;
    char why[160];
    CHECK_EQ(tc_expand_read((const uint8_t *)name, (uint32_t)strlen(name), &p, n, why, sizeof why), 0);
    return p;
}

static int text(const char *s, int16_t *pcm) {
    const int r = tc_music_play(s, (int)strlen(s), 0);
    memset(err, 0, sizeof err);
    tc_music_error((uint8_t *)err, sizeof err - 1);
    tc_audio_render(pcm, SAMPLES);
    tc_music_stop(0);
    return r;
}
static int peak_of(const int16_t *p, int n) { int m = 0; for (int i = 0; i < n; i++) if (abs(p[i]) > m) m = abs(p[i]); return m; }
static double measured_hz(const int16_t *p, int n, double hz) {
    const double base = TC_SAMPLE_RATE / hz;
    double best = 0, best_lag = 0;
    const int periods = 20;
    for (int lag = (int)(periods * base * 0.97); lag <= (int)(periods * base * 1.03); lag++) {
        double s = 0;
        for (int i = 0; i < n / 2; i++) s += (double)p[i] * p[i + lag];
        if (s > best) { best = s; best_lag = lag; }
    }
    return periods * TC_SAMPLE_RATE / best_lag;
}

#define ROWS "... .. ... ...\n... .. ... ...\n... .. ... ...\n... .. ... ...\n"
static void test_text(void) {
    static int16_t a[SAMPLES], b[SAMPLES], c[SAMPLES];
    static const struct { const char *cell; double hz; } notes[] = { {"A-3", 220}, {"A-4", 440}, {"C-5", 523.25} };
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) {
        char s[200];
        snprintf(s, sizeof s, "tracker\ninst 1 @%s vol=0.5\n%s 01 ... ...\n" ROWS ROWS, (const char *[]){"sqr", "clar", "guitar"}[k], notes[i].cell);
        CHECK_EQ(text(s, a), 0);
        CHECK_EQ(err[0], 0);
        const double hz = measured_hz(a + 2000, 8000, notes[i].hz);
        if (hz < notes[i].hz * 0.994 || hz > notes[i].hz * 1.006) { test_failures++; printf("FAIL plays %.2f Hz:\n%s", hz, s); }
    }
    CHECK_EQ(text("tracker\ninst 1 @guitar vol=0.4\ninst 2 wave=tri vol=0.4\nC-4 01 ... ... | E-3 02 ... ...\n" "... .. ... ... | === .. ... ...\nG-4 01 v32 ... | E-3 02 ... ...\n... .. ... 047 | ... .. ... ...\n", a), 0);
    CHECK_EQ(text("tracker\ninst 1 @guitar vol=0.4\nC-4 01 ... ...\n... .. ... ...\nG-4 01 v32 ...\n... .. ... 047\n", b), 0);
    CHECK_EQ(text("tracker\ninst 2 wave=tri vol=0.4\nE-3 02 ... ...\n=== .. ... ...\nE-3 02 ... ...\n... .. ... ...\n", c), 0);
    int differ = 0;
    for (int i = 0; i < SAMPLES; i++) differ += abs(a[i] - b[i] - c[i]) > 1;
    CHECK_EQ(differ, 0);
    CHECK_EQ(text("tracker\ninst 1 wave=@Acoustic-Guitar vol=0.4\nC-4 01 ... ...\n... .. ... ...\nG-4 01 v32 ...\n... .. ... 047\n", c), 0);
    CHECK(!memcmp(b, c, sizeof b));
    tc_music_begin(120, 0);
    CHECK_EQ(tc_music_sample(0, "kick", 4, 128), 0);
    CHECK_EQ(tc_music_mml(0, "o4 l8 c r c r", 13), 0);
    CHECK_EQ(tc_music_go(), 0);
    tc_audio_render(a, SAMPLES);
    CHECK(peak_of(a, 3000) > 3000 && peak_of(a + 10500, 400) < 100 && peak_of(a + 11025, 3000) > 3000);
    CHECK_EQ(text("tracker\ninst 1 @sqr vol=0.5\ninst 2 wave=sq50 vol=0.5 release=0\nC-4 01 ... ...\nC-4 02 ... ...\n=== .. ... ...\n" ROWS, a), 0);
    CHECK(peak_of(a + 2756 + 1000, 1000) > 3000);
    CHECK_EQ(peak_of(a + 2 * 2757 + 500, 5000), 0);
    tc_music_play("tracker\ninst 1 @organ vol=0.5\nC-4 01 ... ...\n" ROWS, 100, 1);
    tc_audio_render(a, 5000);
    tc_music_pause(1); tc_audio_render(b, 1000); CHECK_EQ(peak_of(b, 1000), 0);
    tc_music_pause(0); tc_audio_render(b, 2000); CHECK(peak_of(b, 2000) > 500);
    tc_music_mute(0, 1); tc_audio_render(b, 2000); CHECK_EQ(peak_of(b + 1000, 1000), 0);
    tc_music_mute(0, 0); tc_audio_render(b, 20000); CHECK(peak_of(b + 14000, 6000) > 500);
    tc_music_stop(0); tc_audio_render(b, 8000); CHECK_EQ(peak_of(b + 7000, 1000), 0);
    CHECK_EQ(text("tracker\ninst 1 wave=tri\ninst 2 @violn vol=0.5\nC-4 02 ... ...\n", a), -1);
    CHECK(strstr(err, "line 3") && strstr(err, "@violn") && strstr(err, "@violin"));
    CHECK_EQ(text("tracker\ninst 2 @theremin\nC-4 02 ... ...\n", a), -1);
    CHECK(strstr(err, "@theremin") && strstr(err, "near: @"));
    CHECK_EQ(text("tracker\ninst 1 @guitar vol=0.4 attack=20\nC-4 01 ... ...\n", a), 0);
    CHECK(strstr(err, "warning: tracker line 2") && strstr(err, "envelope"));
    tc_music_begin(120, 0);
    CHECK_EQ(tc_music_sample(0, "snar", 4, 128), -1);
    tc_music_error((uint8_t *)err, sizeof err - 1);
    CHECK(strstr(err, "@snare") != NULL);
    uint32_t n;
    const uint8_t *p = blob("grid.txt", &n);
    char *kept = malloc(n + 1);
    memcpy(kept, p, n); kept[n] = 0;
    CHECK_EQ(text(kept, a), 0);
    p = blob("grid.txt", &n);
    CHECK_EQ(play(p, n, b), -1);
    p = blob("grid.txt", &n);
    CHECK_EQ(tc_music_play((const char *)p, (int)n, 0), 0);
    tc_audio_render(b, SAMPLES);
    CHECK(!memcmp(a, b, sizeof a) && peak_of(a, SAMPLES) > 3000);
    no_set = 1; tc_expand_reset();
    CHECK_EQ(text(kept, b), 0);
    CHECK(strstr(err, "synth voice") && peak_of(b, SAMPLES) > 1000 && memcmp(a, b, sizeof a));
    no_set = 0; tc_expand_reset();
    free(kept);
    tc_audio_reset();
}

int main(void) {
    uint32_t joined_len, unknown_len, n;
    uint8_t *joined = slurp(D "joined.xm", &joined_len), *unknown = slurp(D "unknown.xm", &unknown_len);
    set = slurp(D "instruments.t9", &set_len);
    songs = slurp(D "songs.t9", &songs_len);
    copy = malloc(set_len);
    memcpy(copy, set, set_len);
    tc_board b = *tc_board_now();
    b.body_max = 1216u << 10;
    CHECK_EQ(tc_board_set(&b), 0);

    CHECK_EQ(play(joined, joined_len, want), 0);
    CHECK_EQ(err[0], 0);
    int loud = 0;
    for (int i = 0; i < SAMPLES; i++) loud |= want[i] > 1000;
    CHECK(loud);

    static const char *const names[] = { "named.xm", "padded.xm" };
    for (int i = 0; i < 2; i++) {
        const uint8_t *p = blob(names[i], &n);
        uint8_t *kept = malloc(n);
        memcpy(kept, p, n);
        CHECK_EQ(play(p, n, got), 0);
        CHECK(same());
        CHECK_EQ(err[0], 0);
        CHECK_EQ(play(kept, n, got), 0);
        CHECK(same());
        p = blob(names[i], &n);
        CHECK(!memcmp(p, kept, n));
        free(kept);
    }

    CHECK_EQ(play(unknown, unknown_len, got), 0);
    CHECK(!same() && strstr(err, "no_such") && strstr(err, "no such name"));

    const uint8_t *p = blob("named.xm", &n);
    uint8_t *named = malloc(n);
    memcpy(named, p, n);
    no_set = 1; tc_expand_reset();
    CHECK_EQ(play(named, n, got), 0);
    CHECK(!same() && strstr(err, "cannot be read"));
    no_set = 0; tc_expand_reset();
    for (uint32_t i = 0; i < set_len; i += 97) copy[i] ^= 0x55;
    CHECK_EQ(play(named, n, got), 0);
    CHECK(!same() && err[0]);
    memcpy(copy, set, set_len);
    for (uint32_t i = set_len / 2; i < set_len; i += 97) copy[i] ^= 0x55;
    tc_expand_reset();
    CHECK_EQ(play(named, n, got), 0);
    CHECK(!same() && strstr(err, "cannot be read"));
    memcpy(copy, set, set_len); tc_expand_reset();
    CHECK_EQ(play(named, n, got), 0);
    CHECK(same());
    test_text();
    if (!test_failures) printf("instruments: shared songs sound as joined ones\n");
    return test_failures != 0;
}
