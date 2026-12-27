#include "t9.h"
#ifdef T9_PMIC_AXP2101
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "i2c_bus.h"
#include "axp2101.h"

enum { I2C_TIMEOUT_MS = 10 };
static i2c_master_dev_handle_t dev;
static t9_i2c bus;
static volatile int charging = -1;               /* Charging state at the last battery reading, -1 before the first reading. */

static int i2c_write(void *ctx, const uint8_t *data, size_t n) { return i2c_master_transmit(ctx, data, n, I2C_TIMEOUT_MS) == ESP_OK ? 0 : -1; }
static int i2c_write_read(void *ctx, const uint8_t *w, size_t wn, uint8_t *r, size_t rn) { return i2c_master_transmit_receive(ctx, w, wn, r, rn, I2C_TIMEOUT_MS) == ESP_OK ? 0 : -1; }

void t9_pmic_init(void) {
    i2c_master_bus_handle_t b = t9_i2c_bus();
    const i2c_device_config_t dc = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = T9_PMIC_ADDR, .scl_speed_hz = T9_I2C_HZ };
    if (!b || i2c_master_bus_add_device(b, &dc, &dev) != ESP_OK) { ESP_LOGE("pmic", "no I2C device for the AXP2101 at 0x%02x", T9_PMIC_ADDR); dev = NULL; return; }
    bus = (t9_i2c){ dev, i2c_write, i2c_write_read };
    if (t9_axp2101_init(&bus)) { ESP_LOGE("pmic", "the AXP2101 at 0x%02x does not answer as one: no battery reading", T9_PMIC_ADDR); dev = NULL; }
}

int tc_host_battery_mv(void) {
    if (!dev) return -1;
    charging = t9_axp2101_charging(&bus);
    return t9_axp2101_battery_mv(&bus);
}
int tc_host_battery_charging(void) { return charging; }

int t9_pmic_power_off(void) {
    if (!dev) return -1;
    return t9_axp2101_power_off(&bus);
}
#else
void t9_pmic_init(void) {}
int t9_pmic_power_off(void) { return -1; }
#endif
