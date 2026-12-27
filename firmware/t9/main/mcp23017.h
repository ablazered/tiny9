#ifndef T9_MCP23017_H
#define T9_MCP23017_H
#include <stddef.h>
#include <stdint.h>

typedef struct {
    void *ctx;
    int (*write)(void *ctx, const uint8_t *data, size_t n);                                                       /* One I2C write transaction to the chip. Returns 0 or -1. */
    int (*write_read)(void *ctx, const uint8_t *w, size_t wn, uint8_t *r, size_t rn);                             /* A write, a repeated start and a read in one I2C transaction. Returns 0 or -1. */
} t9_i2c;

/* Sets all pins to inputs, with pull-ups on the bits of `pullups`. INT is open-drain. Interrupts are off because INT is shared with I2S. Returns 0, or -1 if the chip does not answer. */
int t9_mcp23017_init(const t9_i2c *bus, uint16_t pullups);
/* Pin `bit` is GPA0 = 0 to GPB7 = 15. Call after t9_mcp23017_init, which sets all pins to inputs. Returns 0 or -1. */
int t9_mcp23017_output(const t9_i2c *bus, int bit, int level);
/* Bit n of *word is GPAn (n < 8) or GPB(n - 8), 1 = high. Returns 0, or -1 if the chip does not answer (*word is then unchanged). */
int t9_mcp23017_read(const t9_i2c *bus, uint16_t *word);
#endif
