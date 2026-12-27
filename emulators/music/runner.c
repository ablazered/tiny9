#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include "tc.h"
#include "run.h"

enum { FPS = 30, RATE = 22050, STORE_MAX = 40 };
static struct { const char *name; uint8_t *b; uint32_t n; } store[STORE_MAX];
static int stored;
static uint8_t *launched; static uint32_t launched_n;

void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

static uint8_t *slurp(const char *path, uint32_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "runner: cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)len + 1);
    if (fread(b, 1, (size_t)len, f) != (size_t)len) exit(2);
    fclose(f);
    *n = (uint32_t)len;
    return b;
}

/* Body file layout: "T9MU", module length, notices length, list length, module, notices, list. The notices start with the cart name. */
static void load_set(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) { fprintf(stderr, "runner: cannot open %s\n", dir); exit(2); }
    for (struct dirent *e; (e = readdir(d)) && stored < STORE_MAX;) {
        size_t l = strlen(e->d_name);
        if (l < 6 || strcmp(e->d_name + l - 5, ".body")) continue;
        char path[600]; snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        uint32_t n; uint8_t *b = slurp(path, &n);
        if (n < 12 || memcmp(b, "T9MU", 4)) continue;
        uint32_t ml = b[4] | b[5] << 8 | b[6] << 16 | (uint32_t)b[7] << 24, nl = b[8] | b[9] << 8, k = 0;
        char *name = malloc(nl + 1);
        while (k < nl && 12 + ml + k < n && b[12 + ml + k] != '\n') { name[k] = (char)b[12 + ml + k]; k++; }
        name[k] = 0;
        store[stored].name = name; store[stored].b = b; store[stored].n = n; stored++;
    }
    closedir(d);
}

int tc_data_read(const char *name, int off, uint8_t *dst, int len) {
    const uint8_t *b = NULL; uint32_t n = 0;
    if (!name[0]) { b = launched; n = launched_n; }
    for (int i = 0; i < stored && !b; i++) if (!strcmp(store[i].name, name)) { b = store[i].b; n = store[i].n; }
    if (!b || off < 0) return -1;
    if ((uint32_t)off >= n || len <= 0) return 0;
    uint32_t k = n - (uint32_t)off < (uint32_t)len ? n - (uint32_t)off : (uint32_t)len;
    memcpy(dst, b + off, k);
    return (int)k;
}

static uint32_t button(const char *s) {
    static const struct { const char *n; uint32_t m; } B[] = { {"left", TC_BTN_LEFT}, {"right", TC_BTN_RIGHT}, {"up", TC_BTN_UP}, {"down", TC_BTN_DOWN}, {"a", TC_BTN_A}, {"b", TC_BTN_B} };
    for (unsigned i = 0; i < sizeof B / sizeof B[0]; i++) if (!strcmp(s, B[i].n)) return B[i].m;
    fprintf(stderr, "runner: no button %s\n", s); exit(2);
}

static void wav_head(FILE *f, uint32_t samples) {
    uint32_t data = samples * 2, v;
    fwrite("RIFF", 1, 4, f); v = 36 + data; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    v = 16; fwrite(&v, 4, 1, f); uint16_t s = 1; fwrite(&s, 2, 1, f); fwrite(&s, 2, 1, f);
    v = RATE; fwrite(&v, 4, 1, f); v = RATE * 2; fwrite(&v, 4, 1, f); s = 2; fwrite(&s, 2, 1, f); s = 16; fwrite(&s, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: runner music.wasm CART [options] [NAME=BODY ...]\n"); return 2; }
    int kind = -1, frames = 300;
    const char *pbm = NULL, *wav = NULL, *shots = "", *prefix = "shot", *keys = "";
    static tc_board custom;
    int box[4] = {0, 0, 0, 0};
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--file") && i + 1 < argc) kind = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--keys") && i + 1 < argc) keys = argv[++i];
        else if (!strcmp(argv[i], "--pbm") && i + 1 < argc) pbm = argv[++i];
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wav = argv[++i];
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shots = argv[++i];
        else if (!strcmp(argv[i], "--out") && i + 1 < argc) prefix = argv[++i];
        else if (!strcmp(argv[i], "--set") && i + 1 < argc) load_set(argv[++i]);
        else if (!strcmp(argv[i], "--box") && i + 1 < argc) { if (sscanf(argv[++i], "%d,%d,%d,%d", &box[0], &box[1], &box[2], &box[3]) != 4) return 2; }
        else if (!strcmp(argv[i], "--board") && i + 1 < argc) { if (tc_board_set(tc_catalog_find(argv[++i]))) { fprintf(stderr, "runner: no board %s\n", argv[i]); return 2; } }
        else if (!strcmp(argv[i], "--size") && i + 1 < argc) {
            int w, h;
            if (sscanf(argv[++i], "%dx%d", &w, &h) != 2) return 2;
            custom = *tc_catalog_find("esp32s3-ls027b7dh01-400x240");
            custom.id = "custom"; custom.w = (uint16_t)w; custom.h = (uint16_t)h;
            custom.panel_row_bytes = (uint16_t)((w + 7) / 8); custom.panel_frame_bytes = (uint32_t)((w + 7) / 8 * h);
            if (tc_board_set(&custom)) { fprintf(stderr, "runner: size %s does not fit this build\n", argv[i]); return 2; }
        } else { fprintf(stderr, "runner: unknown argument %s\n", argv[i]); return 2; }
    }
    uint32_t wn, bn;
    uint8_t *bin = slurp(argv[1], &wn);
    launched = slurp(argv[2], &bn); launched_n = bn;
    if (tc_run_wasm(bin, wn) != 0) { printf("load failed: %s\n", tc_run_error()); return 1; }
    if ((kind < 0 ? tc_run_wasm_data(launched, bn) : tc_run_wasm_file(launched, bn, kind)) != 0) { printf("cart refused: %s\n", tc_run_error()); return 1; }
    FILE *fp = pbm ? fopen(pbm, "wb") : NULL, *fw = wav ? fopen(wav, "wb") : NULL;
    if (fw) wav_head(fw, 0);
    int peak = 0;
    uint32_t total = 0;
    static int16_t pcm[RATE / FPS + 1];
    for (int k = 0; k < frames; k++) {
        uint32_t mask = 0;
        for (const char *s = keys; *s;) {
            int f; char b[16];
            if (sscanf(s, "%d:%15[a-z]", &f, b) == 2 && k >= f && k < f + 2) mask |= button(b);
            s = strchr(s, ','); if (!s) break; s++;
        }
        tc_set_buttons(mask);
        tc_advance((uint32_t)(((uint64_t)k * 1000 + FPS - 1) / FPS));   /* The time is rounded up so that exactly one update is due on every call. */
        int n = (int)((uint64_t)(k + 1) * RATE / FPS - (uint64_t)k * RATE / FPS);
        tc_audio_render(pcm, n);
        for (int i = 0; i < n; i++) { int a = pcm[i] < 0 ? -pcm[i] : pcm[i]; if (a > peak) peak = a; }
        if (fw) fwrite(pcm, 2, (size_t)n, fw);
        total += (uint32_t)n;
        if (fp) { fprintf(fp, "P4\n%d %d\n", tc_phys_w(), tc_phys_h()); fwrite(tc_screen(), 1, (size_t)tc_phys_bytes(), fp); }
        char tag[16]; snprintf(tag, sizeof tag, ",%d,", k + 1);
        char list[512]; snprintf(list, sizeof list, ",%s,", shots);
        if (strstr(list, tag)) {
            char name[300]; snprintf(name, sizeof name, "%s-%d.bin", prefix, k + 1);
            FILE *f = fopen(name, "wb");
            if (f) { fwrite(tc_screen(), 1, (size_t)tc_phys_bytes(), f); fclose(f); }
        }
    }
    if (fp) fclose(fp);
    if (fw) { fseek(fw, 0, SEEK_SET); wav_head(fw, total); fclose(fw); }
    long ink = 0;
    for (int i = 0; i < tc_phys_bytes(); i++) for (int b = 0; b < 8; b++) ink += tc_screen()[i] >> b & 1;
    uint32_t h = 2166136261u;
    for (int i = 0; i < tc_phys_bytes(); i++) h = (h ^ tc_screen()[i]) * 16777619u;
    uint32_t bh = 2166136261u;
    for (int y = box[1]; y < box[1] + box[3] && y < tc_phys_h(); y++)
        for (int x = box[0]; x < box[0] + box[2] && x < tc_phys_w(); x++) bh = (bh ^ (uint32_t)(tc_screen()[y * tc_phys_stride() + (x >> 3)] >> (7 - (x & 7)) & 1)) * 16777619u;
    printf("runner: frames=%d size=%dx%d ink=%ld sound_peak=%d screen_hash=%08x box_hash=%08x error=%s\n", frames, tc_phys_w(), tc_phys_h(), ink, peak, h, bh, tc_run_error() ? tc_run_error() : "none");
    return tc_run_error() ? 1 : 0;
}
