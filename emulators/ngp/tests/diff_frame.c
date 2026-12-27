/* Compare frames with NgpCraft Emulator (Tixul, MIT). Usage: diff_frame LIBNGPC.SO BIOS ROM FRAMES EVERY OUTDIR [frame:buttons ...] */
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../ngp.h"
#include "ngpc_core.h"

#define FN(name) static __typeof__(&name) f_##name
FN(ngpc_create); FN(ngpc_load_rom); FN(ngpc_load_bios); FN(ngpc_reset); FN(ngpc_run_frames); FN(ngpc_get_framebuffer); FN(ngpc_write_mem); FN(ngpc_set_timing_silicon); FN(ngpc_get_cpu); FN(ngpc_read_mem); FN(ngpc_get_z80); FN(ngpc_apu_write_count); FN(ngpc_set_language);
#define GET(name) if (!(*(void **)&f_##name = dlsym(so, #name))) { puts("no " #name); return 2; }
static uint8_t *file(const char *n, long *len) { FILE *f = fopen(n, "rb"); if (!f) { perror(n); exit(2); } fseek(f, 0, SEEK_END); *len = ftell(f); rewind(f); uint8_t *b = malloc((size_t)*len + 16); if (fread(b, 1, (size_t)*len, f) != (size_t)*len) exit(2); fclose(f); return b; }
static const uint8_t *rom; static long rom_len;
int ng_rom_read(uint32_t at, uint8_t *to, int n) { if (at + (uint32_t)n > (uint32_t)rom_len) return -1; memcpy(to, rom + at, (size_t)n); return 0; }
int main(int c, char **v) {
    if (c < 7) return 2;
    void *so = dlopen(v[1], RTLD_NOW);
    if (!so) { puts(dlerror()); return 2; }
    GET(ngpc_create) GET(ngpc_load_rom) GET(ngpc_load_bios) GET(ngpc_reset) GET(ngpc_run_frames) GET(ngpc_get_framebuffer) GET(ngpc_write_mem) GET(ngpc_set_timing_silicon) GET(ngpc_get_cpu) GET(ngpc_read_mem) GET(ngpc_get_z80) GET(ngpc_apu_write_count) GET(ngpc_set_language)
    long bl; uint8_t *bios = file(v[2], &bl); rom = file(v[3], &rom_len);
    const int frames = atoi(v[4]), every = atoi(v[5]);
    ngpc_t *m = f_ngpc_create();
    f_ngpc_load_rom(m, rom, (size_t)rom_len); f_ngpc_load_bios(m, bios, (size_t)bl); f_ngpc_set_language(m, 1); f_ngpc_reset(m, NGPC_RESET_HANDOFF); f_ngpc_set_timing_silicon(m, 10, 8);
    if (rom_len <= NG_CHIP) memcpy(ng_rom_buffer(), rom, (size_t)rom_len);
    if (ng_load(0, (uint32_t)rom_len)) { puts(ng_error()); return 1; }
    while (!ng_boot()) {}
    static uint16_t fb[NG_W * NG_H];
    double all = 0; int n = 0, same = 0; long snd = 0; int peak = 0;
    uint8_t pad = 0;
    extern uint32_t tlcs_count; double mine = 0, ref = 0;
    for (int f = 1; f <= frames; f++) {
        for (int i = 7; i < c; i++) if (atoi(v[i]) == f) pad = (uint8_t)atoi(strchr(v[i], ':') + 1);
        ngpc_summary_t s;
        f_ngpc_write_mem(m, 0xB0, &pad, 1);
        f_ngpc_run_frames(m, 1, 400000, &s);
        tlcs_count = 0; ng_frame(pad, 1); mine += tlcs_count; ref += s.executed;
        const int16_t *a; const int k = ng_sound(&a); snd += k; for (int i = 0; i < k; i++) if (abs(a[i]) > peak) peak = abs(a[i]);
        f_ngpc_get_framebuffer(m, fb, NG_W * NG_H);
        int eq = 0;
        for (int i = 0; i < NG_W * NG_H; i++) { const int l = ((fb[i] & 15) * 5 + (fb[i] >> 4 & 15) * 10 + (fb[i] >> 8 & 15) * 2) >> 1; eq += l == (ng_pixels[i] & 127); }
        const double q = 100.0 * eq / (NG_W * NG_H); all += q; n++; same += eq == NG_W * NG_H;
        if (f % every == 0) {
            ngpc_cpu_t cp; f_ngpc_get_cpu(m, &cp); ngpc_z80_t z; f_ngpc_get_z80(m, &z);
            printf("frame %d: %.1f%% equal; pc %06X (ref %06X stop %d), Z80 ref run %d, sound writes ref %llu, peak %d\n", f, q, cpu9.pc, cp.pc, s.stop_status, z.running, (unsigned long long)f_ngpc_apu_write_count(m), peak);
            char name[300]; snprintf(name, sizeof name, "%s/f%05d.pgm", v[6], f);
            FILE *o = fopen(name, "wb"); if (!o) { perror(name); return 2; }
            fprintf(o, "P5\n%d %d\n255\n", NG_W * 2 + 8, NG_H);
            for (int y = 0; y < NG_H; y++) { for (int x = 0; x < NG_W; x++) fputc((ng_pixels[y * NG_W + x] & 127) * 2, o); for (int x = 0; x < 8; x++) fputc(255, o); for (int x = 0; x < NG_W; x++) { const int w = fb[y * NG_W + x]; fputc(((w & 15) * 5 + (w >> 4 & 15) * 10 + (w >> 8 & 15) * 2) >> 1 << 1, o); } }
            fclose(o);
        }
    }
    printf("instructions a frame: %.0f, ref %.0f\n", mine / n, ref / n);
    printf("mean %.2f%% of the pixels equal, %d of %d pictures identical, %ld samples\n", all / n, same, n, snd);
    return 0;
}
