#define _POSIX_C_SOURCE 200809L
/* Benchmark of the synth and a module player ([song.xm|song.mod]) per channel-sample, for the audio cost model in core/sys.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "tc.h"

tc_chip_work tc_chip_acc;
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }

static void run(const char *name, int seconds) {
    static int16_t pcm[2205];
    tc_chip_acc.audio_samples = 0;
    double t0 = now();
    for (int i = 0; i < seconds * 10; i++) tc_audio_render(pcm, 2205);
    double dt = now() - t0;
    printf("%-34s %6.2f ms per second of sound, %9u channel-samples counted, %6.2f ns per counted channel-sample\n", name, dt * 1000 / seconds,
           tc_chip_acc.audio_samples, dt * 1e9 / (tc_chip_acc.audio_samples ? tc_chip_acc.audio_samples : 1));
}

int main(int argc, char **argv) {
    char g[2000] = "tracker\ninst 1 wave=sq50 vol=0.2 sustain=1\ninst 2 wave=tri vol=0.2\ninst 3 wave=saw vol=0.2\ninst 4 wave=noise vol=0.1\npattern a\n";
    for (int r = 0; r < 4; r++) { strcat(g, "C-3 01 | E-3 02 | G-3 03 | C-4 04 | C-3 01 | E-3 02 | G-3 03 | C-4 01 | C-3 02 | E-3 03\n"); if (!r) continue; strcat(g, "... .. | ... .. | ... .. | ... .. | ... .. | ... .. | ... .. | ... .. | ... .. | ... ..\n"); }
    if (tc_music_play(g, (int)strlen(g), 1)) { puts("grid failed"); return 1; }
    run("synth: 10 tracks, loop", 20);
    tc_music_stop(0);
    for (int i = 0; i < 8; i++) tc_tone(200 + 50 * i, 5000, TC_WAVE_SQ50, 100);
    run("synth: 8 sfx voices", 4);
    for (int a = 1; a < argc; a++) {
        FILE *f = fopen(argv[a], "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        uint8_t *d = malloc((size_t)n);
        if (fread(d, 1, (size_t)n, f) != (size_t)n) return 1;
        fclose(f);
        if (tc_music_module(d, (int)n, 1)) { printf("%s: refused\n", argv[a]); continue; }
        run(argv[a], 60);
        tc_music_stop(0);
    }
    return 0;
}
