#include "t9.h"
#include "bu.h"
#ifdef T9_EXPANDER_TCA9554
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "i2c_bus.h"
#include "tca9554.h"

enum { I2C_TIMEOUT_MS = 10 };
static i2c_master_dev_handle_t dev;
static t9_i2c bus;
static SemaphoreHandle_t lock;

static int i2c_write(void *ctx, const uint8_t *data, size_t n) { return i2c_master_transmit(ctx, data, n, I2C_TIMEOUT_MS) == ESP_OK ? 0 : -1; }
static int i2c_write_read(void *ctx, const uint8_t *w, size_t wn, uint8_t *r, size_t rn) { return i2c_master_transmit_receive(ctx, w, wn, r, rn, I2C_TIMEOUT_MS) == ESP_OK ? 0 : -1; }

void t9_expander_init(void) {
    i2c_master_bus_handle_t b = t9_i2c_bus();
    const i2c_device_config_t dc = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = T9_EXPANDER_ADDR, .scl_speed_hz = T9_I2C_HZ };
    lock = xSemaphoreCreateMutex();
    if (!b || !lock || i2c_master_bus_add_device(b, &dc, &dev) != ESP_OK) { ESP_LOGE("expander", "no I2C device for the TCA9554 at 0x%02x", T9_EXPANDER_ADDR); dev = NULL; return; }
    bus = (t9_i2c){ dev, i2c_write, i2c_write_read };
    if (t9_tca9554_init(&bus)) { ESP_LOGE("expander", "the TCA9554 at 0x%02x does not answer", T9_EXPANDER_ADDR); dev = NULL; }
}

int bu_expander_out(int bit, int level) {
    if (!dev || bit < 0 || bit > 7) return -1;
    xSemaphoreTake(lock, portMAX_DELAY);
    const int r = t9_tca9554_output(&bus, bit, level);
    xSemaphoreGive(lock);
    return r;
}
#else
void t9_expander_init(void) {}
#endif
