#pragma once
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
typedef struct fake_bus *i2c_master_bus_handle_t;
typedef struct fake_dev *i2c_master_dev_handle_t;
enum { I2C_CLK_SRC_DEFAULT = 0, I2C_ADDR_BIT_LEN_7 = 7 };
typedef struct { int i2c_port, sda_io_num, scl_io_num, clk_source, glitch_ignore_cnt; } i2c_master_bus_config_t;
typedef struct { int dev_addr_length; uint16_t device_address; uint32_t scl_speed_hz; } i2c_device_config_t;
esp_err_t i2c_new_master_bus(const i2c_master_bus_config_t *c, i2c_master_bus_handle_t *b);
esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t b, const i2c_device_config_t *c, i2c_master_dev_handle_t *d);
esp_err_t i2c_master_transmit(i2c_master_dev_handle_t d, const uint8_t *w, size_t wn, int timeout_ms);
esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t d, const uint8_t *w, size_t wn, uint8_t *r, size_t rn, int timeout_ms);
