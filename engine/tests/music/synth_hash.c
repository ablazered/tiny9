#include <stdio.h>
#include <string.h>
#include "tc.h"
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }
static uint32_t fnv(const uint8_t *p, size_t n) { uint32_t h = 2166136261u; while (n--) { h ^= *p++; h *= 16777619u; } return h; }
int main(void) {
    uint32_t total = 2166136261u;
    for (int w = 0; w <= TC_WAVE_NOISE; w++) {
        uint8_t b[12] = {(uint8_t)w, 200, (uint8_t)(300 + w * 70), (uint8_t)((300 + w * 70) >> 8), (uint8_t)(w * 9), 0, 3, 10, 150, 6, 12, (uint8_t)(0x20 + w)};
        tc_audio_reset();
        tc_sfx(b);
        tc_tone_at(7, 880, 90, w, 120);
        tc_tone(220 + w * 11, 60, 2, 150);
        static int16_t pcm[22050];
        tc_audio_render(pcm, 22050);
        uint32_t h = fnv((const uint8_t *)pcm, sizeof pcm);
        printf("wave %d %08x\n", w, h);
        total = (total ^ h) * 16777619u;
    }
    printf("total %08x\n", total);
    static const char *const songs[] = { "t140 l8 o4 cdefgab>c<bagfedc", "t200 l16 o3 cegcegcegcegcegc o5 c4 e4 g4" };
    for (int i = 0; i < 2; i++) {
        static int16_t pcm[44100];
        tc_audio_reset();
        tc_music_play(songs[i], (int)strlen(songs[i]), 1);
        tc_tone(440, 300, 2, 255); tc_tone_at(9, 880, 200, 4, 255); tc_tone_at(20, 100, 400, 6, 255);
        tc_audio_render(pcm, 44100);
        printf("mix %d %08x\n", i, fnv((const uint8_t *)pcm, sizeof pcm));
    }
    static int16_t pcm[4 * TC_SAMPLE_RATE];
    static char grid[16384];
    int n = snprintf(grid, sizeof grid, "tracker\ntempo 140 rows 4 speed 6\ninst 1 wave=sq25 vol=0.7 attack=1 release=30 vibrato=2\ninst 2 wave=tri vol=0.9\ninst 3 wave=noise vol=0.4 release=20\n");
    static const char *const nt[] = { "C-4", "D#4", "G-4", "A#4", "C-5", "F-4" }, *const fx[] = { "...", "037", "102", "203", "446", "A02", "C20", "EC3" };
    for (int p = 0; p < 3; p++) {
        n += snprintf(grid + n, sizeof grid - (size_t)n, "pattern p%d\n", p);
        for (int r = 0; r < 32; r++)
            n += snprintf(grid + n, sizeof grid - (size_t)n, "%s 01 v%02d %s | %s 02 ... %s | %s 03 ... ...\n", r % 4 == 3 ? "===" : nt[(r + p) % 6], 20 + r, fx[(r + p) % 8],
                          r % 2 ? "..." : nt[(r * 5 + p) % 6], fx[(r * 3) % 8], r % 4 ? "..." : "C-6");
    }
    snprintf(grid + n, sizeof grid - (size_t)n, "order p0 p1 p2 p1\nloop\n");
    tc_audio_reset();
    printf("grid rc %d\n", tc_music_play(grid, (int)strlen(grid), 1));
    tc_audio_render(pcm, 4 * TC_SAMPLE_RATE);
    printf("song grid %08x\n", fnv((const uint8_t *)pcm, sizeof pcm));
    tc_audio_reset();
    tc_music_begin(120, 1);
    for (int i = 0; i < 1200; i++) tc_music_note(i % 4, (1199 - i) * 150 + (i % 4) * 37, 110 + (i * 37) % 700, 120 + i % 90, 80 + i % 170, 0);
    tc_music_loop_at(20000);
    printf("notes rc %d\n", tc_music_go());
    tc_audio_render(pcm, 4 * TC_SAMPLE_RATE);
    printf("song notes %08x\n", fnv((const uint8_t *)pcm, sizeof pcm));
    static uint8_t rec[400 * 8];
    for (int i = 0; i < 400; i++) {
        uint8_t *r = rec + i * 8;
        int hz4 = (200 + (i * 53) % 900) * 4;
        r[0] = (uint8_t)(i ? 400 : 0); r[1] = (uint8_t)((i ? 400 : 0) >> 8); r[2] = (uint8_t)((i % 3) | (i % 5 == 4 ? 1 : 2) << 4); r[3] = (uint8_t)(100 + i % 150); r[4] = 0; r[5] = 0;
        r[6] = (uint8_t)hz4; r[7] = (uint8_t)(hz4 >> 8);
    }
    tc_audio_reset();
    tc_music_begin(120, 0);
    tc_music_stream(rec, (int)sizeof rec);
    printf("stream rc %d\n", tc_music_go());
    tc_audio_render(pcm, 4 * TC_SAMPLE_RATE);
    printf("song stream %08x\n", fnv((const uint8_t *)pcm, sizeof pcm));
    FILE *f = fopen("../emulators/music/modules/mountain-king.xm", "rb");
    static uint8_t mod[1 << 18];
    int len = f ? (int)fread(mod, 1, sizeof mod, f) : 0;
    if (f) fclose(f);
    tc_audio_reset();
    printf("module rc %d\n", tc_music_module(mod, len, 1));
    tc_audio_render(pcm, 4 * TC_SAMPLE_RATE);
    printf("song module %08x\n", fnv((const uint8_t *)pcm, sizeof pcm));
    return 0;
}
