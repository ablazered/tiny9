#include "tca9554.h"

enum { INPUT_REG = 0, OUTPUT_REG = 1, POLARITY_REG = 2, CONFIG_REG = 3 };
static uint8_t olat, outputs;     /* Cached output latch and output pin mask. Registers are written as whole bytes, so the cache preserves the other pins. */

static int put(const t9_i2c *bus, uint8_t reg, uint8_t v) { const uint8_t m[2] = { reg, v }; return bus->write(bus->ctx, m, sizeof m); }

int t9_tca9554_init(const t9_i2c *bus) {
    olat = outputs = 0;
    if (put(bus, POLARITY_REG, 0) || put(bus, OUTPUT_REG, 0) || put(bus, CONFIG_REG, 0xFF)) return -1;
    uint8_t v;
    return t9_tca9554_read(bus, &v);
}

int t9_tca9554_output(const t9_i2c *bus, int bit, int level) {
    const uint8_t m = (uint8_t)(1u << bit);
    olat = level ? (uint8_t)(olat | m) : (uint8_t)(olat & ~m);
    outputs |= m;
    return put(bus, OUTPUT_REG, olat) || put(bus, CONFIG_REG, (uint8_t)~outputs) ? -1 : 0;
}

int t9_tca9554_read(const t9_i2c *bus, uint8_t *value) {
    const uint8_t reg = INPUT_REG;
    return bus->write_read(bus->ctx, &reg, 1, value, 1) ? -1 : 0;
}
