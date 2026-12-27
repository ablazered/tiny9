/* SN76489 sound chip with 16-bit mono output. The argument t is in Z80 cycles since the start of the frame. */
#ifndef SN76489_H
#define SN76489_H
#include <stdint.h>
enum { PSG_OUT_MAX = 900 };
void psg_reset(int ti_chip);                                          /* ti_chip 1: the Texas Instruments chip (SG-1000) with 15-bit noise. ti_chip 0: the Sega chip. */
void psg_rate(int32_t cycles_per_sample_256);
void psg_write(uint8_t v, int32_t t);
void psg_stereo(uint8_t v, int32_t t);                                 /* the Game Gear's port 6, mixed to mono */
int psg_end_frame(int32_t t, int32_t frame_t, const int16_t **out);    /* Gets the samples of the frame that ends at t. The next frame starts at t - frame_t. */
#endif
