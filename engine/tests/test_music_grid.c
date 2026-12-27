#include "boards.h"
#include <stdlib.h>
#include "test.h"
#include "arena.h"

static int16_t pcm[1 << 17];

static int grid(const char *s, int loop) { return tc_music_play(s, (int)strlen(s), loop); }
static int err_has(const char *want) {
    uint8_t e[120];
    tc_music_error(e, sizeof e);
    if (strstr((const char *)e, want) == NULL) { test_failures++; printf("FAIL %s:%d: error \"%s\" lacks \"%s\"\n", __FILE__, __LINE__, e, want); return 0; }
    return 1;
}
static void bad(const char *src, const char *want) {
    tc_audio_reset();
    CHECK_EQ(grid(src, 0), -1);
    err_has(want);
}
static int onset_after(int from, int n) {
    int quiet = from == 0 ? 100 : 0;
    for (int i = from; i < n; i++) {
        if (pcm[i] == 0 || (pcm[i] < 40 && pcm[i] > -40)) quiet++; else { if (quiet >= 100) return i; quiet = 0; }
    }
    return -1;
}
static int crossings(int a, int b) { int n = 0; for (int i = a + 1; i < b; i++) n += (pcm[i - 1] < 0) != (pcm[i] < 0); return n; }

static const char *HEAD = "tracker\ntempo 120\nrows 4\ninst 1 wave=sq50 vol=0.8 attack=0 release=0\ninst 2 wave=sq50 vol=0.8 attack=0 release=0\n";

static void song(const char *body, int loop, int n) {
    static char buf[4096];
    snprintf(buf, sizeof buf, "%s%s", HEAD, body);
    tc_audio_reset();
    CHECK_EQ(grid(buf, loop), 0);
    tc_audio_render(pcm, n);
}

static void test_rows(void) {
    /* One row is 60 / (120 * 4) s = 2756.25 samples. Row k starts at sample floor(2756.25 * k). */
    song("pattern a\n"
         "C-4 01 ... ... | ... .. ... ...\n"
         "... .. ... ... | E-4 01 ... ...\n"
         "=== .. ... ... | ... .. ... ...\n"
         "G-4 01 ... ... | === .. ... ...\n"
         "=== .. ... ... | ... .. ... ...\n", 0, 20000);
    CHECK(onset_after(0, 20000) == 0);
    static int16_t ref[20000];
    memcpy(ref, pcm, sizeof ref);
    song("pattern a\n"
         "C-4 01 ... ... | ... .. ... ...\n"
         "... .. ... ... | ... .. ... ...\n"
         "=== .. ... ... | ... .. ... ...\n"
         "G-4 01 ... ... | ... .. ... ...\n"
         "=== .. ... ... | ... .. ... ...\n", 0, 20000);
    int diff = 0;
    while (diff < 20000 && ref[diff] == pcm[diff]) diff++;
    CHECK(diff >= 2756 && diff <= 2757);
    int c = onset_after(5600, 20000);
    CHECK(c >= 8268 && c <= 8269);
    CHECK_EQ(tc_music_playing(), 0);
}

static void test_effects(void) {
    song("pattern a\n"
         "C-4 01 ... ED2 |\n"
         "=== .. ... ... |\n", 0, 8000);
    int d = onset_after(0, 8000);
    CHECK(d >= 918 && d <= 920);

    song("pattern a\n"
         "C-4 01 ... EC2 |\n"
         "... .. ... ... |\n"
         "... .. ... ... |\n", 0, 8000);
    int last = 0;
    for (int i = 0; i < 8000; i++) if (pcm[i]) last = i;
    CHECK(last >= 917 && last <= 920);

    song("pattern a\n"
         "C-4 01 ... FF0 |\n"
         "E-4 01 ... ... |\n"
         "=== .. ... ... |\n", 0, 4200);
    CHECK_EQ(tc_music_playing(), 0);
    song("pattern a\nC-4 01 ... ... |\nE-4 01 ... ... |\n=== .. ... ... |\n", 0, 4200);
    CHECK_EQ(tc_music_playing(), 1);

    song("pattern a\n"
         "A-3 01 ... 0C0 |\n"
         "... .. ... ... |\n", 0, 2756);
    int z0 = crossings(0, 450), z1 = crossings(460, 900);
    CHECK(z0 > 0 && z1 > z0 * 3 / 2);

    song("pattern a\n"
         "C-4 01 v64 ... |\n"
         "... .. ... ... |\n", 0, 2000);
    int full = 0;
    for (int i = 0; i < 2000; i++) if (pcm[i] > full) full = pcm[i];
    song("pattern a\n"
         "C-4 01 v32 ... |\n"
         "... .. ... ... |\n", 0, 2000);
    int half = 0;
    for (int i = 0; i < 2000; i++) if (pcm[i] > half) half = pcm[i];
    CHECK(half > 0 && half * 2 >= full - 100 && half * 2 <= full + 100);

    song("pattern a\n"
         "C-6 01 v00 ... |\n"
         "C-5 .. v63 30F |\n"
         "... .. ... ... |\n", 0, 8000);
    int peak0 = 0, peak1 = 0;
    for (int i = 0; i < 2700; i++) if (pcm[i] > peak0) peak0 = pcm[i];
    for (int i = 2800; i < 5500; i++) if (pcm[i] > peak1) peak1 = pcm[i];
    CHECK_EQ(peak0, 0);
    CHECK(peak1 * 64 >= full * 63 - 6400 && peak1 * 64 <= full * 63 + 6400);
    song("pattern a\n"
         "C-6 01 v00 ... |\n"
         "C-5 .. ... 30F |\n"
         "... .. ... ... |\n", 0, 8000);
    int peak2 = 0;
    for (int i = 0; i < 8000; i++) if (pcm[i] > peak2) peak2 = pcm[i];
    CHECK_EQ(peak2, 0);
}

static void test_header_forms(void) {
    const char *forms[] = { "tracker tempo 240 rows 4\n", "tracker\nrows 4 tempo 240\n", "tracker tempo=240 rows=4\n", "Tracker\n  TEMPO 240\n; comment\nrows 4 // another\n" };
    for (int i = 0; i < 4; i++) {
        char src[200];
        snprintf(src, sizeof src, "%spattern a\nC-4 .. ... ... |\n=== .. ... ... |\n", forms[i]);
        tc_audio_reset();
        CHECK_EQ(grid(src, 0), 0);
        tc_audio_render(pcm, 2700);
        CHECK_EQ(tc_music_playing(), 1);
        tc_audio_render(pcm, 100);
        CHECK_EQ(tc_music_playing(), 0);
    }
}

static void test_loop_and_jump(void) {
    song("pattern a\nC-4 01 ... ... |\n=== .. ... B00 |\n", 0, 2756 * 6);
    CHECK_EQ(tc_music_playing(), 1);
    song("pattern a\nC-4 01 ... ... |\n=== .. ... ... |\n", 1, 2756 * 6);
    CHECK_EQ(tc_music_playing(), 1);
    song("pattern a\nC-4 01 ... D01 |\nE-4 01 ... ... |\npattern b\nG-4 01 ... ... |\n=== .. ... ... |\n", 0, 6000);
    CHECK_EQ(tc_music_playing(), 0);
    song("pattern a\nC-4 01 ... ... |\nE-4 01 ... ... |\npattern b\nG-4 01 ... ... |\n=== .. ... ... |\n", 0, 6000);
    CHECK_EQ(tc_music_playing(), 1);
}

static void test_compat_and_errors(void) {
    /* The input is OpenMPT's clipboard format: compact cells, header line, row without spaces. */
    tc_audio_reset();
    CHECK_EQ(grid("ModPlug Tracker  XM\n|C-501v40...|...........|\n|===.....000|C-501...000|\n", 0), 0);
    tc_audio_render(pcm, 2000);
    CHECK(tc_audio_peak() > 0);
    bad("tracker\nC-4 01 v40 ... | X-9 01\n", "note");
    bad("tracker\nC-4 01 v40 ... | ... .. ... ...\nC-4 01 v40 ...\n", "channels");
    bad("tracker\ninst 1 wave=sq50\nC-4 07 ... ... |\n", "instrument 7");
    bad("tracker\nC-4 01 ... 9ZZ |\n", "effect");
    bad("tracker\nC-4 01 ... 900 |\n", "not supported");
    bad("tracker\ninst 1 wave=banana\n", "wave is sq12");
    bad("tracker\ntempo fast\n", "tempo is a number");
    bad("tracker\ninst 1 wave=sq50\n", "no rows found");
    bad("tracker\nC-4 01 v99 ... |\n", "volume");
    bad("tracker\npattern a\nC-4 01 ... ... |\norder a b\n", "not defined above");
    err_has("tracker line");
    bad("tracker\nC-4 01 v40 ... | E-4 .. ... ... | tail\n", "tail");
    static char big[120000];
    int n = snprintf(big, sizeof big, "tracker\ninst 1 wave=sq50\npattern a\n");
    for (int r = 0; r < 1400 && n < (int)sizeof big - 80; r++) n += snprintf(big + n, sizeof big - (size_t)n, "C-4 01 ... ... | E-4 01 ... ... | G-4 01 ... ... | B-4 01 ... ... |\n");
    const uint32_t cap = tc_lua_mem_cap;
    tc_lua_mem_cap = 64u << 10;
    tc_audio_reset();
    CHECK_EQ(tc_music_play(big, n, 0), -1);
    err_has("out of memory for");
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    tc_lua_mem_cap = cap;
    tc_audio_reset();
    CHECK_EQ(tc_music_play(big, n, 0), 0);
    CHECK(tc_arena_leased_bytes() % 12 == 0 && tc_arena_leased_bytes() >= 5600 * 12);
    CHECK(tc_arena_leased_bytes() < 5600 * 12 * 3);
    tc_audio_reset();
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    CHECK_EQ(grid("tracker\ninst 200 wave=tri vol=0.5\ninst 255 wave=saw\nC-4 200 v40 ... | E-4 255 ... ... |\n", 0), 0);
    bad("tracker\ninst 256 wave=tri\n", "1..255");
    bad("tracker\ninst 1 wave=tri\nC-4 100 ... ... |\n", "instrument 100");
    tc_audio_reset();
}

void test_music_grid(void) {
    test_rows();
    test_effects();
    test_header_forms();
    test_loop_and_jump();
    test_compat_and_errors();
}
