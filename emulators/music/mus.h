#ifndef MUS_H
#define MUS_H
#include "mus_time.h"

enum { MU_LIST_MAX = 32, MU_NAME_MAX = 64, MU_NOTES_MAX = 2048, MU_SCROLL_MAX = 3072 };

typedef struct {
    mm_module mod;
    mt_timeline tl;
    mm_cell cells[MM_ROWS_MAX * MM_CH_MAX];
    int cells_pat, cells_rows;
    int loaded, playing, paused, cur, last_row, ch0, err;
    uint32_t pos;
    int lev[MM_CH_MAX], peak[MM_CH_MAX], last_ins[MM_CH_MAX];   /* channel levels, 0..64 * 256, from the notes of the rows heard */
    char notes[MU_NOTES_MAX];                 /* the cart's notices: first line the title, second the author, then the source and license */
    char list[MU_LIST_MAX][MU_NAME_MAX + 1];
    int nlist, at;                            /* -1 when the module is not in list */
    char scroll[MU_SCROLL_MAX];
    int scroll_len;
    char msg[96];
} mu_state;

extern mu_state mu;
void mu_draw(void);
int mu_visible_channels(void);
#endif
