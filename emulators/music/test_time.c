/* Test of the mus_time.c row timeline against the ibxm module player. Usage: test_time FILE... (exit 1 on a difference) */
#include <stdio.h>
#include <stdlib.h>
#include "../../engine/third_party/ibxm/ibxm_tc.c"
static int shared_instrument(const char *name, struct data *shared) { (void)name; (void)shared; return 0; }
#include "mus_time.h"

enum { RATE = 22050 };
static mt_timeline tl;
static mm_cell work[MM_ROWS_MAX * MM_CH_MAX];

static int check(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { printf("FAIL %s: cannot open\n", path); return 1; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) return 1;
    fclose(f);
    struct data d = { b, (int)n };
    char msg[64] = "";
    struct module *im = module_load(&d, msg);
    mm_module m;
    int mine = mm_open(&m, (const uint8_t *)b, (uint32_t)n);
    if (!im || mine) { printf("FAIL %s: ibxm %s, mus_mod %s\n", path, im ? "reads it" : msg, mine ? mm_error() : "reads it"); return 1; }
    int bad = 0;
    if (m.channels != im->num_channels || m.seq_len != im->sequence_len || m.patterns != im->num_patterns) { printf("FAIL %s: header differs\n", path); bad = 1; }
    for (int c = 0; c < 32 && m.title[c]; c++) if (m.title[c] != im->name[c] && !(im->name[c] < 32 || im->name[c] > 126)) { printf("FAIL %s: title %s vs %s\n", path, m.title, im->name); bad = 1; break; }
    for (int p = 0; p < m.patterns && !bad; p++) {
        int rows = mm_pattern(&m, p, work);
        if (rows != im->patterns[p].num_rows) { printf("FAIL %s: pattern %d has %d rows, ibxm %d\n", path, p, rows, im->patterns[p].num_rows); bad = 1; break; }
        for (int i = 0; i < rows * m.channels; i++) {
            const char *e = &im->patterns[p].data[i * 5];
            const mm_cell *c = &work[i];
            if (c->key != (uint8_t)e[0] || c->ins != (uint8_t)e[1] || c->vol != (uint8_t)e[2] || c->fx != (uint8_t)e[3] || c->param != (uint8_t)e[4]) {
                printf("FAIL %s: pattern %d cell %d: %d %d %d %d %d, ibxm %d %d %d %d %d\n", path, p, i, c->key, c->ins, c->vol, c->fx, c->param,
                       (uint8_t)e[0], (uint8_t)e[1], (uint8_t)e[2], (uint8_t)e[3], (uint8_t)e[4]);
                bad = 1; break;
            }
        }
    }
    mt_build(&tl, &m, RATE, work);
    struct replay *r = new_replay(im, RATE, 1);
    int duration = replay_calculate_duration(r);
    if ((int)tl.end != duration) { printf("FAIL %s: end %u, ibxm duration %d\n", path, tl.end, duration); bad = 1; }
    replay_set_sequence_pos(r, 0);
    uint32_t at = 0;
    int k = 0, pseq = r->seq_pos, prow = r->row;
    if (tl.rows[0].seq != pseq || tl.rows[0].row != prow) { printf("FAIL %s: first row\n", path); bad = 1; }
    while ((int)at < duration && !bad) {                    /* replay_tick enters a new row when the tick counter is reset to the speed. */
        at += (uint32_t)calculate_tick_len(r->tempo, RATE);
        int before = r->tick;
        replay_tick(r);
        int entered = before - 1 <= 0;
        if (!entered || (int)at >= duration) continue;
        k++;
        if (k >= tl.n) break;
        if (tl.rows[k].at != at || tl.rows[k].seq != r->seq_pos || tl.rows[k].row != r->row) {
            printf("FAIL %s: row %d: timeline order %d row %d at %u, ibxm order %d row %d at %u\n", path, k, tl.rows[k].seq, tl.rows[k].row, tl.rows[k].at, r->seq_pos, r->row, at);
            bad = 1;
        }
    }
    if (!bad && k + 1 != tl.n && tl.n < MT_ROWS_MAX) { printf("FAIL %s: %d rows timed, ibxm entered %d\n", path, tl.n, k + 1); bad = 1; }
    if (!bad) printf("ok %s: %s, %d channels, %d rows, %.1f s, title \"%s\"\n", path, m.format == MM_XM ? "XM" : m.format == MM_S3M ? "S3M" : "MOD", m.channels, tl.n, tl.end / (double)RATE, m.title);
    dispose_replay(r);
    dispose_module(im);
    free(b);
    return bad;
}

int main(int argc, char **argv) {
    int bad = 0;
    for (int i = 1; i < argc; i++) bad |= check(argv[i]);
    return bad;
}
