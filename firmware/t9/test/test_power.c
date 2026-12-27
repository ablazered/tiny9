#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "axp2101.h"
#include "tca9554.h"

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

static struct { uint8_t reg[256]; int fail, writes; uint8_t log[64][2]; } chip;
static int w_(void *ctx, const uint8_t *d, size_t n) {
    (void)ctx;
    if (chip.fail) return -1;
    CHECK(n == 2);
    if (chip.writes < 64) { chip.log[chip.writes][0] = d[0]; chip.log[chip.writes][1] = d[1]; }
    chip.writes++;
    chip.reg[d[0]] = d[1];
    return 0;
}
static int wr_(void *ctx, const uint8_t *w, size_t wn, uint8_t *r, size_t rn) { (void)ctx; if (chip.fail) return -1; CHECK(wn == 1 && rn == 1); r[0] = chip.reg[w[0]]; return 0; }
static const t9_i2c bus = { NULL, w_, wr_ };

static void tca(void) {
    memset(&chip, 0, sizeof chip);
    chip.reg[0] = 0xA5;
    CHECK(t9_tca9554_init(&bus) == 0);
    CHECK(chip.reg[3] == 0xFF && chip.reg[2] == 0 && chip.reg[1] == 0);
    chip.writes = 0;
    CHECK(t9_tca9554_output(&bus, 1, 1) == 0);
    CHECK(chip.writes == 2 && chip.log[0][0] == 1 && chip.log[0][1] == 0x02 && chip.log[1][0] == 3 && chip.log[1][1] == 0xFD);
    CHECK(t9_tca9554_output(&bus, 7, 1) == 0);
    CHECK(chip.reg[1] == 0x82 && chip.reg[3] == 0x7D);
    CHECK(t9_tca9554_output(&bus, 1, 0) == 0);
    CHECK(chip.reg[1] == 0x80 && chip.reg[3] == 0x7D);
    uint8_t v = 0;
    CHECK(t9_tca9554_read(&bus, &v) == 0 && v == 0xA5);
    chip.fail = 1;
    v = 0x11;
    CHECK(t9_tca9554_read(&bus, &v) == -1 && v == 0x11);
    CHECK(t9_tca9554_output(&bus, 2, 1) == -1 && t9_tca9554_init(&bus) == -1);
}

static void axp(void) {
    memset(&chip, 0, sizeof chip);
    CHECK(t9_axp2101_init(&bus) == -1);
    chip.reg[0x03] = 0x4A | 0x30;
    chip.reg[0x68] = 0x06; chip.reg[0x30] = 0x10; chip.reg[0x62] = 0xE4;
    CHECK(t9_axp2101_init(&bus) == 0);
    CHECK(chip.reg[0x68] == 0x07 && chip.reg[0x30] == 0x11);
    CHECK(chip.reg[0x62] == 0xEB);
    CHECK(t9_axp2101_battery_mv(&bus) == -1);
    chip.reg[0x00] = 0x08;
    chip.reg[0x34] = 0x10 | 0xE0; chip.reg[0x35] = 0x68;
    CHECK(t9_axp2101_battery_mv(&bus) == 4200);
    chip.reg[0x01] = 1 << 5; CHECK(t9_axp2101_charging(&bus) == 1);
    chip.reg[0x01] = 2 << 5; CHECK(t9_axp2101_charging(&bus) == 0);
    chip.reg[0x01] = 0;      CHECK(t9_axp2101_charging(&bus) == 0);
    chip.reg[0x10] = 0x44;
    CHECK(t9_axp2101_power_off(&bus) == 0 && chip.reg[0x10] == 0x45);
    chip.fail = 1;
    CHECK(t9_axp2101_battery_mv(&bus) == -1 && t9_axp2101_charging(&bus) == -1 && t9_axp2101_power_off(&bus) == -1);
}

int main(void) { tca(); axp(); printf("power: ok\n"); return 0; }
