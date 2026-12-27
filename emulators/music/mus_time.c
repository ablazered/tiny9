/* Row timing based on replay_row and replay_tick of ibxm (third_party/ibxm/ibxm.c, BSD-3, Martin Cameron), without channels. The check order matches ibxm. */
#include "mus_time.h"

static uint8_t play_count[MM_SEQ_MAX * MM_ROWS_MAX];   /* Times each row of each order was entered outside a pattern loop, as ibxm's play_count. */
static uint32_t count_at[MM_SEQ_MAX];

typedef struct {
    const mm_module *m;
    mm_cell *cells;
    int cells_pat, seq_pos, break_pos, row, next_row, tick, speed, tempo, pl_count, pl_chan;
    int pl_row[MM_CH_MAX];
} flow;

static int rows_of(const mm_module *m, int seq) { int p = m->seq[seq]; return p < m->patterns ? m->pat_rows[p] : 0; }

static void row(flow *f) {
    const mm_module *m = f->m;
    if (f->next_row < 0) { f->break_pos = f->seq_pos + 1; f->next_row = 0; }
    if (f->break_pos >= 0) {
        if (f->break_pos >= m->seq_len) f->break_pos = f->next_row = 0;
        while (m->seq[f->break_pos] >= m->patterns) {
            f->break_pos++;
            if (f->break_pos >= m->seq_len) f->break_pos = f->next_row = 0;
        }
        f->seq_pos = f->break_pos;
        for (int c = 0; c < m->channels; c++) f->pl_row[c] = 0;
        f->break_pos = -1;
    }
    int pat = m->seq[f->seq_pos], rows = m->pat_rows[pat];
    if (f->cells_pat != pat) { mm_pattern(m, pat, f->cells); f->cells_pat = pat; }
    f->row = f->next_row;
    if (f->row >= rows) f->row = 0;
    uint8_t *cnt = &play_count[count_at[f->seq_pos] + (uint32_t)f->row];
    if (f->pl_count < 0 && *cnt < 127) (*cnt)++;
    f->next_row = f->row + 1;
    if (f->next_row >= rows) f->next_row = -1;
    for (int c = 0; c < m->channels; c++) {
        const mm_cell *n = &f->cells[f->row * m->channels + c];
        int fx = n->fx, param = n->param;
        if (fx == 0xE) { fx = 0x70 | param >> 4; param &= 0xF; }
        if (fx == 0x93) { fx = 0xF0 | param >> 4; param &= 0xF; }
        switch (fx) {
        case 0x81: if (param > 0) f->tick = f->speed = param; break;
        case 0xB: case 0x82: if (f->pl_count < 0) { f->break_pos = param; f->next_row = 0; } break;
        case 0xD: case 0x83:
            if (f->pl_count < 0) { if (f->break_pos < 0) f->break_pos = f->seq_pos + 1; f->next_row = (param >> 4) * 10 + (param & 0xF); }
            break;
        case 0xF: if (param > 0) { if (param < 32) f->tick = f->speed = param; else f->tempo = param; } break;
        case 0x94: if (param > 32) f->tempo = param; break;
        case 0x76: case 0xFB:
            if (param == 0) f->pl_row[c] = f->row;
            if (f->pl_row[c] < f->row && f->break_pos < 0) {
                if (f->pl_count < 0) { f->pl_count = param; f->pl_chan = c; }
                if (f->pl_chan == c) {
                    if (f->pl_count == 0) f->pl_row[c] = f->row + 1; else f->next_row = f->pl_row[c];
                    f->pl_count--;
                }
            }
            break;
        case 0x7E: case 0xFE: f->tick = f->speed + f->speed * param; break;
        }
    }
}

static int tick(flow *f) {
    if (--f->tick <= 0) { f->tick = f->speed; row(f); return 1; }
    return 0;
}
static int repeated(const flow *f) { return play_count[count_at[f->seq_pos] + (uint32_t)f->row] - 1 >= 1; }

void mt_build(mt_timeline *t, const mm_module *m, int rate, mm_cell *work) {
    flow f = { .m = m, .cells = work, .cells_pat = -1, .break_pos = 0, .next_row = 0, .tick = 1, .pl_count = -1, .pl_chan = -1 };
    f.speed = m->speed > 0 ? m->speed : 6;
    f.tempo = m->tempo >= 32 && m->tempo <= 255 ? m->tempo : 125;
    uint32_t total = 0;
    for (int s = 0; s < m->seq_len; s++) { count_at[s] = total; total += (uint32_t)rows_of(m, s); }
    for (uint32_t i = 0; i < total; i++) play_count[i] = 0;
    t->n = 0;
    uint32_t at = 0;
    tick(&f);
    for (;;) {
        if (t->n < MT_ROWS_MAX) { mt_row *r = &t->rows[t->n++]; r->at = at; r->seq = (uint8_t)f.seq_pos; r->row = (uint8_t)f.row; r->ticks = (uint8_t)(f.tick > 255 ? 255 : f.tick); r->tempo = (uint8_t)f.tempo; }
        for (;;) {
            at += (uint32_t)mt_tick_len(rate, f.tempo);
            int entered = tick(&f);
            if (repeated(&f) || at > (uint32_t)rate * 7200) { t->end = at; return; }   /* The 2 hour limit ends a pass that never repeats a row. */
            if (entered) break;
        }
    }
}

int mt_find(const mt_timeline *t, uint32_t s) {
    int lo = 0, hi = t->n - 1;
    if (hi < 0) return 0;
    while (lo < hi) { int mid = (lo + hi + 1) / 2; if (t->rows[mid].at <= s) lo = mid; else hi = mid - 1; }
    return lo;
}
