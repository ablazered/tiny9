#pragma once
#include <stdint.h>
#include "esp_err.h"
typedef enum { GPIO_MODE_INPUT } gpio_mode_t;
typedef enum { GPIO_PULLUP_DISABLE, GPIO_PULLUP_ENABLE } gpio_pullup_t;
typedef enum { GPIO_PULLDOWN_DISABLE, GPIO_PULLDOWN_ENABLE } gpio_pulldown_t;
typedef struct { uint64_t pin_bit_mask; gpio_mode_t mode; gpio_pullup_t pull_up_en; gpio_pulldown_t pull_down_en; } gpio_config_t;
extern int fake_gpio_level[64];
extern uint64_t fake_gpio_pullup;
static inline esp_err_t gpio_config(const gpio_config_t *c) { if (c->pull_up_en) fake_gpio_pullup |= c->pin_bit_mask; return ESP_OK; }
static inline int gpio_get_level(int pin) { return fake_gpio_level[pin]; }
