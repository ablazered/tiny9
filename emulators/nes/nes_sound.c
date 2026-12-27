/* NES sound of one frame, halved to 22050 Hz and resampled to refill the audio ring. A slow machine plays slower and lower, without gaps. */
#include "nes_core.h"
#include "../common/plat.h"

enum { SRC_MAX = 450, OUT_MAX = 2 * SRC_MAX, GAIN = 128, LEAK = 255, FILL = 880 };    /* FILL: ring level restored at every update (40 ms of sound), enough for 25 updates per second. */
static int pending = -1;
static int x_prev, y_prev;
static int16_t last;

void nn_sound_reset(void) { pending = -1; x_prev = y_prev = 0; last = 0; }
static int16_t filter(int x) {
    int y = x - x_prev + (y_prev * LEAK >> 8);
    x_prev = x; y_prev = y;
    return (int16_t)(y > 32767 ? 32767 : y < -32768 ? -32768 : y);
}
void nn_sound(const uint8_t *in, int n) {
    int16_t src[SRC_MAX], out[OUT_MAX];
    int k = 0, i = 0;
    if (pending >= 0 && n > 0) { src[k++] = filter((pending + in[0]) * GAIN); pending = -1; i = 1; }
    for (; i + 1 < n && k < SRC_MAX; i += 2) src[k++] = filter((in[i] + in[i + 1]) * GAIN);
    if (i < n) pending = in[i];
    if (k == 0) return;
    const int room = p_pcm_free();
    int want = FILL - (PCM_RING - room);
    if (want < k / 2) want = k / 2;
    if (want > 2 * k) want = 2 * k;
    if (want > room) want = room;
    if (want <= 0) { last = src[k - 1]; return; }
    const uint32_t step = ((uint32_t)k << 16) / (uint32_t)want;
    uint32_t t = step;
    for (int j = 0; j < want; j++, t += step) {
        const int pos = (int)(t >> 16) - 1, frac = (int)(t & 0xFFFF);
        const int a = pos < 0 ? last : src[pos], b = src[pos + 1 < k ? pos + 1 : k - 1];
        out[j] = (int16_t)(a + (int)(((int64_t)(b - a) * frac) >> 16));
    }
    out[want - 1] = src[k - 1];
    last = src[k - 1];
    p_pcm_push(out, want);
}
