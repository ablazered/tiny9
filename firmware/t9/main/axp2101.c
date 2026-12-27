#include "axp2101.h"

enum { STATUS1 = 0x00, STATUS2 = 0x01, IC_TYPE = 0x03, COMMON_CONFIG = 0x10, ADC_CHANNEL_CTRL = 0x30, ADC_BATT_H = 0x34, ADC_BATT_L = 0x35, ICC_CHG_SET = 0x62, BAT_DET_CTRL = 0x68 };
enum { CHIP_ID = 0x4A, ID_MASK = 0xCF, BAT_PRESENT = 1 << 3, CHARGING_STATE = 1, SOFT_POWER_OFF = 1 << 0, BATT_ADC_ON = 1 << 0, BAT_DET_ON = 1 << 0,
       CHG_CURR_MASK = 0x1F, CHG_CURR_500MA = 11 };   /* ICC_CHG_SET bits 4..0: 1 to 8 are 25 to 200 mA in steps of 25, 9 is 300 mA, 10 is 400 mA, 11 is 500 mA, 12 to 16 are 600 to 1000 mA. */

static int get(const t9_i2c *bus, uint8_t reg, uint8_t *v) { return bus->write_read(bus->ctx, &reg, 1, v, 1) ? -1 : 0; }
static int set_bits(const t9_i2c *bus, uint8_t reg, uint8_t mask) {
    uint8_t v;
    if (get(bus, reg, &v)) return -1;
    const uint8_t m[2] = { reg, (uint8_t)(v | mask) };
    return bus->write(bus->ctx, m, sizeof m);
}

int t9_axp2101_init(const t9_i2c *bus) {
    uint8_t id;
    if (get(bus, IC_TYPE, &id) || (id & ID_MASK) != CHIP_ID) return -1;
    uint8_t c;
    if (set_bits(bus, BAT_DET_CTRL, BAT_DET_ON) || set_bits(bus, ADC_CHANNEL_CTRL, BATT_ADC_ON) || get(bus, ICC_CHG_SET, &c)) return -1;
    const uint8_t m[2] = { ICC_CHG_SET, (uint8_t)((c & ~CHG_CURR_MASK) | CHG_CURR_500MA) };      /* 500 mA is the maximum for a 1000 mAh cell */
    return bus->write(bus->ctx, m, sizeof m) ? -1 : 0;
}

int t9_axp2101_battery_mv(const t9_i2c *bus) {
    uint8_t s, h, l;
    if (get(bus, STATUS1, &s) || !(s & BAT_PRESENT) || get(bus, ADC_BATT_H, &h) || get(bus, ADC_BATT_L, &l)) return -1;
    return (h & 0x1F) << 8 | l;
}

int t9_axp2101_charging(const t9_i2c *bus) {
    uint8_t s;
    if (get(bus, STATUS2, &s)) return -1;
    return (s >> 5) == CHARGING_STATE;
}

int t9_axp2101_power_off(const t9_i2c *bus) { return set_bits(bus, COMMON_CONFIG, SOFT_POWER_OFF); }
