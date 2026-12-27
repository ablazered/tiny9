/* Audio path arithmetic. No IDF types: host tests build this code. */
#ifndef T9_AUDIO_CONV_H
#define T9_AUDIO_CONV_H
#include <stdint.h>

/* Linear resampler, Q24 phase. Call t9_resamp_need(), then t9_resamp_run(). The MAX98357A rejects a 22050 Hz word clock: upsample to 44100 Hz. */
enum { T9_RS_ONE = 1 << 24 };
typedef struct { uint32_t step, frac; int16_t a, b; } t9_resamp;
void t9_resamp_init(t9_resamp *r, uint32_t in_hz, uint32_t out_hz);
int t9_resamp_need(const t9_resamp *r, int n_out);                            /* input samples the next n_out outputs consume (n_out >= 1) */
void t9_resamp_run(t9_resamp *r, const int16_t *in, int16_t *out, int n_out);

enum { T9_DMA_DESC = 4, T9_DMA_MS = 4 };
#define T9_DMA_FRAMES(rate) ((((rate) * T9_DMA_MS / 1000) + 7) & ~7)
static inline int t9_dma_frames(int rate) { return T9_DMA_FRAMES(rate); }
static inline int t9_dma_latency_us(int rate) { return (int)(1000000LL * T9_DMA_DESC * t9_dma_frames(rate) / rate); }

/* Mic frame: two int32 (left, right). The sample is the top 16 bits of the chosen slot (INMP441: 24 bits, MSB first, in 32). */
void t9_mic_pick(const int32_t *frames, int n, int right, int16_t *out);

/* t9_amp_step returns the new amplifier state. loud = 0: all samples are 0. frames: chunk length. */
enum { T9_AMP_IDLE_MS = 2000 };
typedef struct { uint32_t quiet_frames; uint8_t on; } t9_amp;
int t9_amp_step(t9_amp *s, int loud, int frames, int rate);
#endif
