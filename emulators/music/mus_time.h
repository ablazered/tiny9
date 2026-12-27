/* Row times of a music module, in output-rate samples from the start of a pass, following the row flow of the engine's module player (ibxm's replay_row and replay_tick). */
#ifndef MUS_TIME_H
#define MUS_TIME_H
#include "mus_mod.h"

enum { MT_ROWS_MAX = 16384 };   /* Maximum number of timed rows per pass. In a longer pass, the last timed row is shown until the end. */

typedef struct { uint32_t at; uint8_t seq, row, ticks, tempo; } mt_row;   /* at: sample of the first tick of the row. */

typedef struct {
    mt_row rows[MT_ROWS_MAX];
    int n;
    uint32_t end;
} mt_timeline;

/* work is a pattern buffer of MM_ROWS_MAX * MM_CH_MAX cells. */
void mt_build(mt_timeline *t, const mm_module *m, int rate, mm_cell *work);
/* Index of the row heard at sample s (0 before the first row, n - 1 after the last row). */
int mt_find(const mt_timeline *t, uint32_t s);
/* The tick length in samples at tempo bpm is counted as ibxm counts it. */
static inline int mt_tick_len(int rate, int tempo) { return rate * 5 / (tempo * 2); }
#endif
