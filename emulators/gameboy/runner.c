/* Headless Game Boy runner. --mode N: 0 tones, 1 threshold, 2 Bayer, 3 Atkinson. --dump writes PGM (4 shades) and PBM (console picture). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gb_prog.h"
#include "gb_core.h"
#include "gb_apu.h"
#include "gb_sound.h"
#include "tc.h"
#include "pic.h"

static uint8_t *slurp(const char *path, long *n) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)*n + 1);
    if (fread(b, 1, (size_t)*n, f) != (size_t)*n) exit(2);
    fclose(f);
    return b;
}
static int shade_at(int x, int y) { return gb_screen()[y * GB_PIC_ROW + x / 4] >> (6 - 2 * (x % 4)) & 3; }
static void dump(const char *prefix, int frame) {
    char name[300];
    snprintf(name, sizeof name, "%s-%d.pgm", prefix, frame);
    FILE *f = fopen(name, "wb");
    if (!f) return;
    fprintf(f, "P5\n160 144\n3\n");
    for (int y = 0; y < GB_H; y++) for (int x = 0; x < GB_W; x++) fputc(3 - shade_at(x, y), f);
    fclose(f);
    snprintf(name, sizeof name, "%s-%d.pbm", prefix, frame);
    f = fopen(name, "wb");
    if (!f) return;
    tc_cls(0);
    tc_blit_pal(gp_picture(0), GB_H * GB_PIC_ROW, GB_W, GB_H, GB_PIC_ROW, 0, 0, gb_palette(), 16, TC_PAL_BPP2 | TC_OPAQUE | (gp_threshold() ? TC_PAL_PREFER(TC_PIC_THRESHOLD) : 0));
    fprintf(f, "P4\n160 144\n");
    for (int y = 0; y < GB_H; y++) for (int x = 0; x < GB_ROW; x++) {
        int b = 0;
        for (int k = 0; k < 8; k++) b = b << 1 | tc_pget(x * 8 + k, y);
        fputc(b, f);
    }
    fclose(f);
}
static int button(const char *s) {
    static const char *N[] = { "left", "right", "up", "down", "a", "b", "x", "y", "start", "select" };
    for (int i = 0; i < 10; i++) if (!strcmp(s, N[i])) return i;
    return atoi(s);
}
static void wav_header(FILE *f, uint32_t n) {
    uint32_t v;
    fwrite("RIFF", 1, 4, f); v = 36 + n * 2; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    v = 16; fwrite(&v, 4, 1, f); uint16_t s = 1; fwrite(&s, 2, 1, f); fwrite(&s, 2, 1, f);
    v = 22050; fwrite(&v, 4, 1, f); v = 44100; fwrite(&v, 4, 1, f); s = 2; fwrite(&s, 2, 1, f); s = 16; fwrite(&s, 2, 1, f);
    fwrite("data", 1, 4, f); v = n * 2; fwrite(&v, 4, 1, f);
}
int main(int argc, char **argv) {
    const char *rom = 0, *prefix = "gb", *wavf = 0, *apuf = 0, *savef = 0;
    int frames = 100, dumps[256], nd = 0, keys[256][3], nk = 0, serial = 0, mode = -1;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--rom") && i + 1 < argc) rom = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wavf = argv[++i];
        else if (!strcmp(argv[i], "--apu") && i + 1 < argc) apuf = argv[++i];
        else if (!strcmp(argv[i], "--save") && i + 1 < argc) savef = argv[++i];
        else if (!strcmp(argv[i], "--solo") && i + 1 < argc) gb_sound_mask = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--serial")) serial = 1;
        else if (!strcmp(argv[i], "--mode") && i + 1 < argc) mode = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--dump") && i + 2 < argc) {
            for (char *s = strtok(argv[++i], ","); s && nd < 256; s = strtok(0, ",")) dumps[nd++] = atoi(s);
            prefix = argv[++i];
        } else if (!strcmp(argv[i], "--press") && i + 1 < argc) {
            for (char *s = strtok(argv[++i], ","); s && nk < 256; s = strtok(0, ",")) {
                char b[16]; sscanf(s, "%d:%d:%15s", &keys[nk][0], &keys[nk][1], b); keys[nk][2] = button(b); nk++;
            }
        }
    }
    if (!rom) { fprintf(stderr, "usage: runner --rom FILE [--frames N] ...\n"); return 2; }
    tc_set_screen(GB_W, GB_H);
    tc_color(7);
    while (mode >= 0 && mode < TC_PIC_MODES && tc_pic_mode() != mode) tc_pic_mode_step(1);
    long rn;
    uint8_t *r = slurp(rom, &rn);
    uint8_t *b = gp_buffer((int)(GP_HDR + rn));
    if (!b) { fprintf(stderr, "ROM too large\n"); return 2; }
    memset(b, 0, GP_HDR);
    b[0] = 1; b[4] = (uint8_t)rn; b[5] = (uint8_t)(rn >> 8); b[6] = (uint8_t)(rn >> 16);
    memcpy(b + GP_HDR, r, (size_t)rn);
    tc_audio_reset();
    if (savef) { FILE *sf = fopen(savef, "rb"); if (sf) { static uint8_t sb[65536]; size_t k = fread(sb, 1, sizeof sb, sf); fclose(sf); tc_save_put(0, sb, (int)k); } }
    if (gp_start((int)(GP_HDR + rn))) { fprintf(stderr, "start failed: %s\n", gp_error()); return 1; }
    { uint8_t none[10] = { 0 }, a[5] = { 0, 0, 0, 0, 1 }; gp_update(none, a); }   /* The A button closes the pages with the license notice of the emulated machine. */
    FILE *wav = wavf ? fopen(wavf, "wb") : 0, *apu = apuf ? fopen(apuf, "w") : 0;
    if (wav) wav_header(wav, 0);
    uint8_t btn[10], nav[5];
    long samples = 0, owed = 0;
    for (int fr = 1; fr <= frames; fr++) {
        memset(btn, 0, sizeof btn); memset(nav, 0, sizeof nav);
        for (int k = 0; k < nk; k++) if (fr >= keys[k][0] && fr < keys[k][0] + keys[k][1]) {
            btn[keys[k][2]] = 1;
            if (fr == keys[k][0] && keys[k][2] < 5) nav[keys[k][2]] = 1;
        }
        gp_update(btn, nav);
        if (apu) for (int c = 0; c < 4; c++) {
            gb_chan_t ch; int on = gb_apu_chan(c, &ch);
            fprintf(apu, "%d %d %d %d %d %d\n", fr, c, on, ch.vol, ch.freq, ch.duty);
        }
        for (int d = 0; d < nd; d++) if (dumps[d] == fr) dump(prefix, fr);
        owed += 22050; int n = (int)(owed / 60); owed -= (long)n * 60;
        static int16_t out[2048];
        for (int left = n; left > 0; ) { int c = left > 2048 ? 2048 : left; tc_audio_render(out, c); if (wav) fwrite(out, 2, (size_t)c, wav); left -= c; samples += c; }
    }
    if (wav) { fseek(wav, 0, SEEK_SET); wav_header(wav, (uint32_t)samples); fclose(wav); }
    if (apu) fclose(apu);
    if (savef) { static uint8_t sb[65536]; tc_save_get(0, sb, 65536); FILE *sf = fopen(savef, "wb"); fwrite(sb, 1, sizeof sb, sf); fclose(sf); }
    if (serial) { int sn; const uint8_t *so = gbc_serial(&sn); fwrite(so, 1, (size_t)sn, stdout); printf("\n"); }
    uint32_t cn; uint8_t *cram = gbc_sram(&cn);
    if (cram && cn > 8 && cram[1] == 0xDE && cram[2] == 0xB0 && cram[3] == 0x61) {   /* blargg test ROMs write the result to cartridge RAM: a status byte and a text. */
        printf("test status=%d text=", cram[0]);
        for (unsigned i = 4; i < cn && cram[i]; i++) putchar(cram[i]);
        printf("\n");
    }
    unsigned h = 2166136261u;
    for (int p = 0; p < 2; p++) for (int y = 0; y < GB_H; y++) for (int i = 0; i < GB_ROW; i++) {
        int plane = 0;
        for (int k = 0; k < 8; k++) plane = plane << 1 | (shade_at(i * 8 + k, y) >> p & 1);
        h = (h ^ (unsigned)plane) * 16777619u;
    }
    printf("frames=%d sound_starts=%d voice_mismatch=%d picture_hash=%08x\n", frames, gb_sound_starts, gb_sound_mismatch, h);
    return 0;
}
