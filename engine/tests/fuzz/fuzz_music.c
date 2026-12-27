#include <stdio.h>
#include <string.h>
#include "tc.h"
#include "fuzz.h"

#define IBXM_VERSION fz_version
#define module_load fz_module_load
#define dispose_module fz_dispose_module
#define new_replay fz_new_replay
#define dispose_replay fz_dispose_replay
#define replay_calculate_duration fz_replay_calculate_duration
#define replay_seek fz_replay_seek
#define replay_set_sequence_pos fz_replay_set_sequence_pos
#define replay_get_audio fz_replay_get_audio
#define replay_get_sequence_pos fz_replay_get_sequence_pos
#define replay_get_row fz_replay_get_row
#define calculate_mix_buf_len fz_calculate_mix_buf_len
enum { BLOCKS = 4096 };
static size_t budget, held, sizes[BLOCKS];
static void *blocks[BLOCKS];
static void *fz_calloc(size_t n, size_t size) {
    if (size && n > budget / size) return NULL;
    if (n * size > budget - held) return NULL;
    for (int i = 0; i < BLOCKS; i++) if (!blocks[i]) { blocks[i] = fuzz_alloc(n * size, size < 2 ? 1 : size < 4 ? 2 : 8); if (blocks[i]) held += sizes[i] = n * size; return blocks[i]; }
    return NULL;
}
static void fz_free(void *p) { for (int i = 0; p && i < BLOCKS; i++) if (blocks[i] == p) { fuzz_free(p); held -= sizes[i]; blocks[i] = NULL; return; } }
#define calloc fz_calloc
#define free fz_free
#include "../../third_party/ibxm/ibxm_tc.c"
#undef calloc
#undef free
static struct data whole;
static int shared_instrument(const char *name, struct data *shared) {
    const int at = (name[0] & 0xFF) * 16;
    if (at >= whole.length) return 0;
    shared->buffer = whole.buffer + at;
    shared->length = whole.length - at;
    return 1;
}

void *tc_host_music(void *p, size_t old, size_t n) {
    void *q = NULL;
    if (n > budget) return NULL;
    if (n) { q = fuzz_alloc(n, 16); if (q && p) memcpy(q, p, old < n ? old : n); }
    if (n && !q) return NULL;
    if (p) fuzz_free(p);
    return q;
}

int tc_instrument_read(const char *name, const uint8_t **p, uint32_t *len) {
    static uint8_t buf[32768];
    char path[64];
    snprintf(path, sizeof path, "instruments/%s.xmi", name);
    FILE *f = strchr(name, '/') ? NULL : fopen(path, "rb");
    if (!f) return -1;
    *len = (uint32_t)fread(buf, 1, sizeof buf, f);
    *p = buf;
    fclose(f);
    return 0;
}

void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

static void alone(const uint8_t *data, size_t len) {
    struct data d = { (char *)(uintptr_t)data, (int)len };
    char msg[64] = "";
    whole = d;
    struct module *m = module_load(&d, msg);
    if (!m) { FUZZ_CHECK(held == 0); return; }
    FUZZ_CHECK(m->num_channels <= 32 && m->sequence_len <= 256);
    struct replay *r = new_replay(m, TC_SAMPLE_RATE, 1);
    int *buf = fz_calloc((size_t)calculate_mix_buf_len(TC_SAMPLE_RATE), sizeof(int));
    if (r && buf) for (int tick = 0, samples = 0; tick < 400 && samples < 3 * TC_SAMPLE_RATE; tick++) {
        samples += replay_get_audio(r, buf, 0);
        for (int c = 0; c < m->num_channels; c++) FUZZ_CHECK(r->channels[c].ampl >= 0 && r->channels[c].ampl <= 127 << 8);       /* The bound follows from the maximum volume (64), gain (127) and envelope (64), so the mixer's products fit an int. */
    }
    fz_free(buf);
    if (r) dispose_replay(r);
    dispose_module(m);
    FUZZ_CHECK(held == 0);
}

void fuzz_one(const uint8_t *data, size_t len) {
    static int16_t out[512];
    if (len > 1 << 20) return;
    const uint8_t last = len ? data[len - 1] : 0;              /* A quarter of the inputs get a small memory budget that can run out during the load. */
    budget = last & 3 ? 4 << 20 : (size_t)(last + 1) << 9;
    alone(data, len);
    tc_audio_reset();
    const int text = len > 7 && !memcmp(data, "tracker", 7);
    if (!(text ? tc_music_play((const char *)data, (int)len, len & 1) : tc_music_module(data, (int)len, len & 1))) {
        for (int i = 0; i < 40; i++) {
            if (i == 10) tc_music_mute(1, 1);
            if (i == 20) tc_music_tempo(0);
            if (i == 30) tc_music_vol(-1, 100);
            tc_audio_render(out, 512);
            FUZZ_CHECK(tc_music_pos() >= 0);
        }
    }
    tc_audio_reset();
}
