/* Headless 1-bit frame dumper for tools/png.py. Usage: fx_shot PROGRAM.lua OUT_PREFIX FRAME[,FRAME...] [MASK@FRAME[-FRAME]...] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "run.h"

void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

int main(int argc, char **argv) {
    if (argc < 4) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    static char src[400000];
    size_t n = fread(src, 1, sizeof src - 1, f);
    fclose(f);
    tc_set_scale(1);
    if (tc_run_lua(src, (uint32_t)n) != 0) { printf("load: %s\n", tc_run_error()); return 1; }
    int want[64], nw = 0;
    for (char *p = strtok(argv[3], ","); p && nw < 64; p = strtok(NULL, ",")) want[nw++] = atoi(p);
    uint32_t now = 0;
    for (int i = 0; i < nw; i++) {
        while ((int)tc_frame() < want[i]) {
            uint32_t mask = 0;
            for (int a = 4; a < argc; a++) {
                int m, f0, f1;
                if (sscanf(argv[a], "%d@%d-%d", &m, &f0, &f1) == 3 || (sscanf(argv[a], "%d@%d", &m, &f0) == 2 && (f1 = f0) >= 0))
                    if ((int)tc_frame() >= f0 && (int)tc_frame() <= f1) mask |= (uint32_t)m;
            }
            tc_set_buttons(mask);
            now += 34;
            tc_advance(now);
        }
        char name[256];
        snprintf(name, sizeof name, "%s_%d.bin", argv[2], want[i]);
        FILE *o = fopen(name, "wb");
        fwrite(tc_screen(), 1, (size_t)tc_phys_bytes(), o);
        fclose(o);
    }
    if (tc_run_error()) printf("error: %s\n", tc_run_error());
    return 0;
}
