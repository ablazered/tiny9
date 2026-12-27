/* The whole game built for the host computer, with the console calls that the game needs. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#pragma clang diagnostic ignored "-Wunknown-attributes"
#pragma clang diagnostic ignored "-Wignored-attributes"
#define memcpy my_memcpy
#define memset my_memset
#define exit tc_exit
#define srand tc_srand
#define rect tc_rect
#define line tc_line
#define clock tc_clock
#ifdef main_c
#include main_c
#else
#include "../src/main.c"
#endif
#undef memcpy
#undef memset
#undef exit
#undef srand
int tc_i_data_read(const char *name, int nl, int off, void *dst, int n) { (void)name; (void)nl; static FILE *f; if (!f && !(f = fopen(getenv("CITY") ? getenv("CITY") : "data/city.dat", "rb"))) return -1; fseek(f, off, SEEK_SET); return (int)fread(dst, 1, (size_t)n, f); }
const unsigned char *test_fb(void); int test_screen(int w, int h);
static int BW = 400, BH = 240, held, pressed; static FILE *wav;
int width(void) { static int set; if (!set) { set = 1; test_screen(BW, BH); } return BW; } int height(void) { return BH; } int set_fps(int f) { return f; } int rndi(int n) { return rand() % n; }
#ifndef main_c
int btn(int i) { return held >> i & 1; } int btnp(int i, int a, int b) { (void)a; (void)b; return pressed >> i & 1; }
#endif
int save_get(int o, void *p, int n) { const char *f = getenv("SAVE"); if (!f) return -1; FILE *q = fopen(f, "rb"); memset(p, 0, (size_t)n); if (!q) return 0; fseek(q, o, SEEK_SET); fread(p, 1, (size_t)n, q); fclose(q); return 0; }
int save_put(int o, const void *p, int n) { const char *f = getenv("SAVE"); if (!f) return 0; FILE *q = fopen(f, "r+b"); if (!q) { q = fopen(f, "w+b"); static char z[65536]; fwrite(z, 1, sizeof z, q); } fseek(q, o, SEEK_SET); fwrite(p, 1, (size_t)n, q); fclose(q); return 0; }
int pcm_free(void) { return 736; } int pcm_push(const void *s, int n) { if (wav) fwrite(s, 1, (size_t)n, wav); return n / 2; }
int music_play(const void *s, int n, int l) { (void)s; (void)n; (void)l; return 0; } int music_error(void *o, int n) { (void)o; (void)n; return 0; } void music_vol(int t, int v) { (void)t; (void)v; } void tc_i_printh(const char *s, int n) { printf("%.*s\n", n, s); }
static void pgm(const char *n) { FILE *f = fopen(n, "wb"); fprintf(f, "P5 %d %d 255\n", W, H); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) fputc(test_fb()[y * (W / 8) + x / 8] >> (7 - x % 8) & 1 ? 0 : 255, f); fclose(f); }
void music_mute(int t, int on) { (void)t; (void)on; } static int music_stands; int music_pause(int on) { return music_stands = on; }
__attribute__((weak)) int tc_clock(void) { return 0; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }
