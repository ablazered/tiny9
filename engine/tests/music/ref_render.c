/* Reference module renderer using libopenmpt (BSD-3), not part of the engine. Arguments: IN OUT.wav [seconds] [rate] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <libopenmpt/libopenmpt.h>

static void put32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void put16(FILE *f, uint16_t v) { fwrite(&v, 2, 1, f); }

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: ref_render IN OUT.wav [seconds] [rate]\n"); return 2; }
    FILE *in = fopen(argv[1], "rb");
    if (!in) { perror(argv[1]); return 1; }
    fseek(in, 0, SEEK_END); long n = ftell(in); fseek(in, 0, SEEK_SET);
    void *data = malloc((size_t)n);
    if (fread(data, 1, (size_t)n, in) != (size_t)n) return 1;
    fclose(in);
    int secs = argc > 3 ? atoi(argv[3]) : 60, rate = argc > 4 ? atoi(argv[4]) : 22050;
    int err = 0;
    openmpt_module *m = openmpt_module_create_from_memory2(data, (size_t)n, NULL, NULL, NULL, NULL, &err, NULL, NULL);
    if (!m) { fprintf(stderr, "libopenmpt error %d\n", err); return 1; }
    openmpt_module_set_render_param(m, OPENMPT_MODULE_RENDER_INTERPOLATIONFILTER_LENGTH, 2);
    openmpt_module_set_repeat_count(m, 0);
    long total = (long)secs * rate;
    FILE *w = fopen(argv[2], "wb");
    fwrite("RIFF", 1, 4, w); put32(w, 36 + (uint32_t)total * 2); fwrite("WAVEfmt ", 1, 8, w); put32(w, 16); put16(w, 1); put16(w, 1);
    put32(w, (uint32_t)rate); put32(w, (uint32_t)rate * 2); put16(w, 2); put16(w, 16); fwrite("data", 1, 4, w); put32(w, (uint32_t)total * 2);
    static int16_t pcm[2048];
    long done = 0;
    while (done < total) {
        int c = total - done < 2048 ? (int)(total - done) : 2048;
        size_t got = openmpt_module_read_mono(m, rate, (size_t)c, pcm);
        if (got < (size_t)c) memset(pcm + got, 0, ((size_t)c - got) * 2);
        fwrite(pcm, 2, (size_t)c, w);
        done += c;
    }
    printf("%s: %s, %.1f s long, %d channels\n", argv[1], openmpt_module_get_metadata(m, "type_long"), openmpt_module_get_duration_seconds(m),
           openmpt_module_get_num_channels(m));
    fclose(w);
    return 0;
}
