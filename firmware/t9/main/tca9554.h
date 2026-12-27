/* Registers are from the TCA9554 datasheet, SCPS130. */
#ifndef T9_TCA9554_H
#define T9_TCA9554_H
#include "mcp23017.h"

/* Makes every pin an input (as at power-on), with no inversion and output latch 0. Returns 0, or -1 if the chip does not answer. */
int t9_tca9554_init(const t9_i2c *bus);
/* Makes pin `bit` (0..7) an output at the given level, with no glitch to the old latch value. Keeps the other latches. Returns 0, or -1 (no answer). */
int t9_tca9554_output(const t9_i2c *bus, int bit, int level);
/* Reads the pin levels into *value, bit n = EXIOn. Returns 0, or -1 with *value unchanged. */
int t9_tca9554_read(const t9_i2c *bus, uint8_t *value);
#endif
