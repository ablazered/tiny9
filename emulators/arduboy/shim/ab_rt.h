#ifndef AB_RT_H
#define AB_RT_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void ab_charge_us(uint32_t us);
extern uint32_t ab_pixels;            /* drawPixel() calls since the last charge, used to charge AVR drawing time (AB_COST_PIXEL_US_X2). */
int ab_frame_due(uint8_t frame_ms);
uint64_t ab_now_us(void);
uint32_t ab_tick_offset_ms(uint64_t at_us);
/* Screen buffer for display() (1 KB). The buffer goes to the host once, at the end of the tick, so only the last picture is shown. */
uint8_t *ab_screen_begin(void);
#ifdef __cplusplus
}
#endif
#endif
