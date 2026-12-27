/* X-Powers AXP2101: battery voltage, charging state, power off. Register addresses and bit positions are from the open-source XPowersLib by Lewis He (MIT, src/REG/AXP2101Constants.h, src/XPowersAXP2101.hpp). */
#ifndef T9_AXP2101_H
#define T9_AXP2101_H
#include "mcp23017.h"

/* Sets the charge current to 500 mA and enables battery detection and the voltage ADC. Returns 0, or -1 on no answer or wrong chip. */
int t9_axp2101_init(const t9_i2c *bus);
/* Returns -1 when no battery is connected or the bus fails. */
int t9_axp2101_battery_mv(const t9_i2c *bus);
/* Returns 1 while charging, 0 otherwise, -1 when the bus fails. */
int t9_axp2101_charging(const t9_i2c *bus);
/* All rails except RTC turn off. The power key restarts the chip and resets the ESP32-S3 through PWROK. Returns 0, or -1 if the bus fails. */
int t9_axp2101_power_off(const t9_i2c *bus);
#endif
