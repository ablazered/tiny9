/* Runs a Lua program headless and dumps the screen. Usage: p8_run main.lua FRAMES OUT.bin [button mask per frame ...]. The last mask repeats. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tc.h"
#include "run.h"

static uint8_t hostsave[TC_SAVE_SIZE];
void tc_host_save_load(uint8_t *buf, int len) { memcpy(buf, hostsave, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { memcpy(hostsave, buf, (size_t)len); }

int main(int argc, char **argv) {
    if (argc < 4) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *src = malloc((size_t)n + 1);
    if (fread(src, 1, (size_t)n, f) != (size_t)n) return 2;
    fclose(f);
    tc_srand(1);
    int r = tc_run_lua(src, (uint32_t)n);
    printf("load: %d %s\n", r, tc_run_error() ? tc_run_error() : "ok");
    uint32_t now = 0, mask = 0;
    for (int i = 0, frames = atoi(argv[2]); i < frames; i++) {
        if (4 + i < argc) mask = (uint32_t)atoi(argv[4 + i]);
        tc_set_buttons(mask);
        now += 34;
        tc_advance(now);
    }
    printf("after: %s\n", tc_run_error() ? tc_run_error() : "ok");
    f = fopen(argv[3], "wb");
    fwrite(tc_screen(), 1, tc_phys_bytes(), f);
    fclose(f);
    return 0;
}
