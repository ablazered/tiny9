/* Register addresses are those of IOCON.BANK = 0 (datasheet DS20001952, table 3-5). */
#include "mcp23017.h"

enum { IODIRA = 0x00, GPINTENA = 0x04, IOCON = 0x0A, GPPUA = 0x0C, GPIOA = 0x12, OLATA = 0x14 };
enum { IOCON_MIRROR = 1 << 6, IOCON_ODR = 1 << 2 };

static int put(const t9_i2c *bus, uint8_t reg, uint8_t a, uint8_t b) {
    const uint8_t m[3] = { reg, a, b };
    return bus->write(bus->ctx, m, sizeof m);
}

static uint16_t olat, outputs;       /* Register pairs are written whole, so these copies of the output latch and output pin mask preserve the other pins. */

int t9_mcp23017_init(const t9_i2c *bus, uint16_t pullups) {
    olat = outputs = 0;
    const uint8_t iocon[2] = { IOCON, IOCON_MIRROR | IOCON_ODR };
    if (bus->write(bus->ctx, iocon, sizeof iocon)) return -1;
    if (put(bus, IODIRA, 0xFF, 0xFF) || put(bus, GPINTENA, 0, 0) || put(bus, GPPUA, pullups & 0xFF, pullups >> 8)) return -1;
    uint16_t w;
    return t9_mcp23017_read(bus, &w);
}

int t9_mcp23017_output(const t9_i2c *bus, int bit, int level) {
    const uint16_t m = (uint16_t)(1u << bit);
    olat = level ? (uint16_t)(olat | m) : (uint16_t)(olat & ~m);
    outputs |= m;
    const uint16_t dir = (uint16_t)~outputs;
    return put(bus, OLATA, olat & 0xFF, olat >> 8) || put(bus, IODIRA, dir & 0xFF, dir >> 8) ? -1 : 0;     /* Write OLAT before IODIR, so that a pin drives the correct level as soon as the pin becomes an output. */
}

int t9_mcp23017_read(const t9_i2c *bus, uint16_t *word) {
    const uint8_t reg = GPIOA;
    uint8_t d[2];
    if (bus->write_read(bus->ctx, &reg, 1, d, sizeof d)) return -1;
    *word = (uint16_t)(d[0] | d[1] << 8);
    return 0;
}
