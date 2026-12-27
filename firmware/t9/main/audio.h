/* Device sound over I2S: MAX98357A amplifier or ES8311 codec (also the microphone), set by the board file's audio section. */
#ifndef T9_AUDIO_H
#define T9_AUDIO_H
#include <stdint.h>
#include "t9.h"

enum { T9_AUDIO_HIST = 64 };
typedef struct {
    uint32_t rate, frames, desc, latency_us;                /* frames: per DMA buffer. desc: number of DMA buffers. */
    uint32_t chunks, underruns;
    uint32_t render_avg_us, render_max_us, lock_max_us;
    uint32_t amp_on, amp_switches;
    uint32_t mic_on, mic_samples, mic_overruns;             /* mic_samples counts 48 kHz samples. mic_overruns counts samples dropped because the engine does not take them. */
    uint32_t stack_free;
    uint32_t render_hist[T9_AUDIO_HIST];                    /* render_hist[i]: buffers with a tc_audio_render time of i tenths of a millisecond. The last bin also counts longer times. */
} t9_audio_stats;

#ifndef T9_RECEIVER_IMAGE
void audio_lock(void);                  /* Held around every audio call of the core and while rendering. */
void audio_unlock(void);
#endif
#if defined(T9_AUDIO_I2S) && !defined(T9_RECEIVER_IMAGE)
#define T9_HAS_AUDIO 1
void t9_audio_init(void);               /* Call after tc_board_set, before the first program. A part that fails is logged and left out. */
void t9_audio_run(void);                /* Starts the output task: call after a wake has restored the engine's state, before the engine loop. */
void t9_audio_quiesce(int on);          /* 1: stops the audio task from using the engine's state and turns the amplifier off (for the hibernation snapshot). 0: resumes. */
void t9_audio_poll(void);               /* Call on every engine loop turn. While the "receive by sound" screen listens, runs the microphone and passes 48 kHz samples to the modem. */
void t9_audio_stats_get(t9_audio_stats *s);
void t9_audio_stats_reset(void);
#else
#define T9_HAS_AUDIO 0
static inline void t9_audio_init(void) {}
static inline void t9_audio_run(void) {}
static inline void t9_audio_quiesce(int on) { (void)on; }
static inline void t9_audio_poll(void) {}
#endif
#endif
