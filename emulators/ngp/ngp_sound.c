/* Machine sound for the engine's ring. The host takes blocks, so extra samples wait in a FIFO and the chip rate follows the mean backlog. */
#include "ngp_prog.h"
#include "plat.h"

enum { FIFO = 2048, TARGET = 900, ONE = 4096, NOMINAL = NG_FRAME / 2 * 60 / 25 * 256 / (22050 / 25) };      /* TARGET: samples in the ring and here after a frame, 41 ms. NOMINAL: Z80 cycles in a sample times 256 at 60 frames a second */
static int16_t fifo[FIFO];
static int have, mean16, trim;                       /* mean16: mean backlog times 16. trim: accumulated rate correction in units of 1/4096, times 128. */

void snd_reset(void) { have = 0; mean16 = TARGET * 16; trim = 0; psg_rate(NOMINAL); }
static void flush(void) {
    const int n = p_pcm_push(fifo, have);
    if (n <= 0) return;
    for (int i = n; i < have; i++) fifo[i - n] = fifo[i];
    have -= n;
}
void snd_frame(void) {
    const int16_t *s;
    int n = ng_sound(&s);
    flush();
    if (n > FIFO - have) n = FIFO - have;
    for (int i = 0; i < n; i++) fifo[have + i] = s[i];
    have += n;
    flush();
    const int all = have + PCM_RING - p_pcm_free();
    mean16 += all - mean16 / 16;
    const int off = TARGET - mean16 / 16;
    trim += off;
    if (trim > ONE * 128) trim = ONE * 128;
    if (trim < -ONE * 32) trim = -ONE * 32;
    int r = ONE + trim / 128 + off / 2;
    if (r < ONE / 2) r = ONE / 2;
    if (r > ONE * 2) r = ONE * 2;
    psg_rate((int32_t)((int64_t)NOMINAL * ONE / r));
}
