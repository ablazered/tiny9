/* Sound of the emulated machine, written into the engine's ring. The sample length follows the mean number of waiting samples to keep the pitch steady. */
#include "plat.h"
#include "sega.h"
#include "sega_prog.h"

enum { FIFO = 3072, TARGET = 1400, ONE = 4096 };      /* TARGET: samples in the ring and here after a frame, 63 ms: a full ring (46 ms) for an update that comes late, and enough here to fill it again */
static int16_t fifo[FIFO];
static int have, nominal, mean16, trim;              /* nominal: Z80 cycles per sample times 256. mean16: mean waiting samples times 16. trim: correction in 1/4096 units times 128. */

void sp_sound_reset(int fps) { have = 0; mean16 = TARGET * 16; trim = 0; nominal = sg_lines() * SG_LINE_T * fps / 25 * 256 / (PCM_RATE / 25); psg_rate(nominal); }
void sp_pump(void) {
    const int n = p_pcm_push(fifo, have);
    if (n <= 0) return;
    for (int i = n; i < have; i++) fifo[i - n] = fifo[i];
    have -= n;
}
void sp_sound(void) {
    const int16_t *s;
    int n = sg_sound(&s);
    sp_pump();
    if (n > FIFO - have) n = FIFO - have;
    for (int i = 0; i < n; i++) fifo[have + i] = s[i];
    have += n;
    sp_pump();
    const int all = have + PCM_RING - p_pcm_free();
    mean16 += all - mean16 / 16;
    const int off = TARGET - mean16 / 16;
    trim += off;
    if (trim > ONE * 128) trim = ONE * 128;
    if (trim < -ONE * 32) trim = -ONE * 32;
    int r = ONE + trim / 128 + off / 2;              /* Samples to make per sample at the nominal rate, in 1/4096 units. */
    if (r < ONE / 2) r = ONE / 2;
    if (r > ONE * 2) r = ONE * 2;
    psg_rate((int32_t)((int64_t)nominal * ONE / r));
}
