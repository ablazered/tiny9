#include "i2c_bus.h"
#include "esp_log.h"
#include "t9.h"

i2c_master_bus_handle_t t9_i2c_bus(void) {
#ifdef T9_I2C_SDA
    static i2c_master_bus_handle_t bus;
    if (!bus) {
        const i2c_master_bus_config_t c = { .i2c_port = -1, .sda_io_num = T9_I2C_SDA, .scl_io_num = T9_I2C_SCL, .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7 };
        if (i2c_new_master_bus(&c, &bus) != ESP_OK) { ESP_LOGE("i2c", "the board's I2C bus (SDA %d, SCL %d) failed", T9_I2C_SDA, T9_I2C_SCL); bus = NULL; }
    }
    return bus;
#else
    return NULL;
#endif
}
