#ifndef GB_APU_H
#define GB_APU_H
#include <stdint.h>

/* State of one channel. Channel index: 0 pulse 1, 1 pulse 2, 2 wave, 3 noise. */
typedef struct {
    uint8_t on;                         /* audible: powered, DAC on, enabled and routed to an output */
    uint8_t vol;                        /* 0..15, current envelope value (wave: from the volume code) */
    uint8_t duty;                       /* pulse: 0..3 = 12.5, 25, 50, 75 % */
    uint8_t env_dir, env_period;        /* envelope direction (1 up, 255 down, 0 none) and period in steps of 1/64 s */
    uint8_t env_left;
    uint16_t freq;                      /* pulse and wave: value of the 11-bit frequency register */
    uint8_t nshift, nwidth, ndiv;
    int16_t len_left;                   /* length ticks (1/256 s) until the channel stops, -1 when the length is not used */
} gb_chan_t;

void gb_apu_init(void);                  /* Sets the state after the boot ROM. Call before the start-up writes of the core. */
int gb_apu_sync(uint32_t sysctr, int limit);   /* sysctr: 16-bit divider (DIV = bits 8..15). Returns the steps run, at most limit. Call before register access, at least every 65536 T-states. */
uint8_t gb_apu_rd(uint8_t reg);          /* reg: address minus 0xFF00 (0x10..0x3F) */
void gb_apu_wr(uint8_t reg, uint8_t v);
void gb_apu_frame_seq(void);
int gb_apu_chan(int ch, gb_chan_t *o);
uint8_t gb_apu_master(void);             /* NR50: the larger of the left and right volumes, 1..8 */
const uint8_t *gb_apu_wave(void);        /* wave RAM, 16 bytes */
extern uint8_t gb_apu_trigger[4];        /* trigger count per channel since the last clear by the sound layer */
#endif
