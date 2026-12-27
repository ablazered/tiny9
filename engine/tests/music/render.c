#define _POSIX_C_SOURCE 200809L
/* render IN OUT.wav [seconds] [loop]: play a song file through the core's music player and write a 22050 Hz mono 16-bit WAV. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "tc.h"

tc_chip_work tc_chip_acc;
int tc_host_audio_latency_ms(void) { return 0; }
static void put32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void put16(FILE *f, uint16_t v) { fwrite(&v, 2, 1, f); }

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: render IN OUT.wav [seconds] [loop]\n"); return 2; }
    FILE *in = fopen(argv[1], "rb");
    if (!in) { perror(argv[1]); return 1; }
    fseek(in, 0, SEEK_END); long n = ftell(in); fseek(in, 0, SEEK_SET);
    uint8_t *data = malloc((size_t)n + 1);
    if (fread(data, 1, (size_t)n, in) != (size_t)n) return 1;
    fclose(in);
    int secs = argc > 3 ? atoi(argv[3]) : 60, loop = argc > 4 ? atoi(argv[4]) : 0;
    if (tc_music_play((const char *)data, (int)n, loop)) {
        uint8_t e[120]; tc_music_error(e, sizeof e);
        fprintf(stderr, "%s: %s\n", argv[1], e);
        return 1;
    }
    FILE *w = fopen(argv[2], "wb");
    long total = (long)secs * TC_SAMPLE_RATE;
    fwrite("RIFF", 1, 4, w); put32(w, 36 + (uint32_t)total * 2); fwrite("WAVEfmt ", 1, 8, w); put32(w, 16); put16(w, 1); put16(w, 1);
    put32(w, TC_SAMPLE_RATE); put32(w, TC_SAMPLE_RATE * 2); put16(w, 2); put16(w, 16); fwrite("data", 1, 4, w); put32(w, (uint32_t)total * 2);
    static int16_t pcm[2048];
    long done = 0, peak = 0;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    while (done < total) {
        int c = total - done < 2048 ? (int)(total - done) : 2048;
        tc_audio_render(pcm, c);
        for (int i = 0; i < c; i++) if (abs(pcm[i]) > peak) peak = abs(pcm[i]);
        fwrite(pcm, 2, (size_t)c, w);
        done += c;
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double dt = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_nsec - t0.tv_nsec) / 1e9;
    printf("%s: %d s rendered, peak %ld, %.1f ms per second of sound, playing at end: %d, channel-samples %u\n", argv[1], secs, peak,
           dt * 1000 / secs, tc_music_playing(), tc_chip_acc.audio_samples);
    fclose(w);
    return 0;
}
