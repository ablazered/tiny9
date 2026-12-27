/* Headless SameBoy Core (MIT). Usage: ref_sameboy BOOT.bin ROM FRAMES OUT.wav [--press FRAME:LEN:BUTTON,...] [--mute CHANNELMASK] [--dump N,N,.. PREFIX] [--save FILE]. Frame numbers start at the end of the boot ROM. */
#define GB_INTERNAL
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Core/gb.h"

static int16_t *pcm; static long npcm, cap;
static void on_sample(GB_gameboy_t *gb, GB_sample_t *s) {
    (void)gb;
    if (npcm == cap) { cap = cap ? cap * 2 : 1 << 20; pcm = realloc(pcm, (size_t)cap * 2); }
    pcm[npcm++] = (int16_t)(((int)s->left + (int)s->right) / 2);
}
static uint32_t rgb(GB_gameboy_t *gb, uint8_t r, uint8_t g, uint8_t b) { (void)gb; (void)b; (void)g; return r; }
static int key(const char *s) {
    static const char *N[] = { "right", "left", "up", "down", "a", "b", "select", "start" };
    for (int i = 0; i < 8; i++) if (!strcmp(s, N[i])) return i;
    return -1;
}
int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: ref_sameboy BOOT.bin ROM FRAMES OUT.wav [...]\n"); return 2; }
    int frames = atoi(argv[3]), keys[256][3], nk = 0, dumps[64], nd = 0, mute = 0;
    const char *prefix = "ref";
    for (int i = 5; i < argc; i++) {
        if (!strcmp(argv[i], "--mute") && i + 1 < argc) mute = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--press") && i + 1 < argc) for (char *s = strtok(argv[++i], ","); s && nk < 256; s = strtok(0, ",")) { char b[16]; sscanf(s, "%d:%d:%15s", &keys[nk][0], &keys[nk][1], b); keys[nk][2] = key(b); nk++; }
        else if (!strcmp(argv[i], "--dump") && i + 2 < argc) { for (char *s = strtok(argv[++i], ","); s && nd < 64; s = strtok(0, ",")) dumps[nd++] = atoi(s); prefix = argv[++i]; }
    }
    static GB_gameboy_t gb;
    static uint32_t pix[160 * 144];
    GB_init(&gb, GB_MODEL_DMG_B);
    if (GB_load_boot_rom(&gb, argv[1])) { fprintf(stderr, "boot rom\n"); return 2; }
    if (GB_load_rom(&gb, argv[2])) { fprintf(stderr, "rom\n"); return 2; }
    GB_set_pixels_output(&gb, pix);
    GB_set_rgb_encode_callback(&gb, rgb);
    GB_set_sample_rate(&gb, 22050);
    GB_set_highpass_filter_mode(&gb, GB_HIGHPASS_ACCURATE);
    GB_apu_set_sample_callback(&gb, on_sample);
    for (int c = 0; c < 4; c++) if (mute >> c & 1) GB_set_channel_muted(&gb, (GB_channel_t)c, true);
    int boot_frames = 0;
    while (!gb.boot_rom_finished && boot_frames < 2000) { GB_run_frame(&gb); boot_frames++; }
    npcm = 0;
    for (int fr = 1; fr <= frames; fr++) {
        int held[8] = { 0 };
        for (int k = 0; k < nk; k++) if (keys[k][2] >= 0 && fr >= keys[k][0] && fr < keys[k][0] + keys[k][1]) held[keys[k][2]] = 1;
        for (int b = 0; b < 8; b++) GB_set_key_state(&gb, (GB_key_t)b, held[b]);
        GB_run_frame(&gb);
        for (int d = 0; d < nd; d++) if (dumps[d] == fr) {
            char name[300]; snprintf(name, sizeof name, "%s-%d.pgm", prefix, fr);
            FILE *f = fopen(name, "wb"); fprintf(f, "P5\n160 144\n255\n");
            for (int i = 0; i < 160 * 144; i++) fputc((int)(pix[i] & 255), f);
            fclose(f);
        }
    }
    FILE *w = fopen(argv[4], "wb");
    uint32_t v, n = (uint32_t)npcm; uint16_t s;
    fwrite("RIFF", 1, 4, w); v = 36 + n * 2; fwrite(&v, 4, 1, w); fwrite("WAVEfmt ", 1, 8, w);
    v = 16; fwrite(&v, 4, 1, w); s = 1; fwrite(&s, 2, 1, w); fwrite(&s, 2, 1, w);
    v = 22050; fwrite(&v, 4, 1, w); v = 44100; fwrite(&v, 4, 1, w); s = 2; fwrite(&s, 2, 1, w); s = 16; fwrite(&s, 2, 1, w);
    fwrite("data", 1, 4, w); v = n * 2; fwrite(&v, 4, 1, w);
    fwrite(pcm, 2, n, w); fclose(w);
    printf("boot_frames=%d samples=%ld\n", boot_frames, npcm);
    return 0;
}
