#include <string.h>
#include "esp_log.h"
#include "t9.h"
#include "bu.h"
#if T9_BTN_MCP23017
#include "driver/i2c_master.h"
#include "mcp23017.h"
#endif

#define X(n, p) { #n, p },
static const struct { const char *name; int pin; } btn[] = { T9_BTN_LIST(X) };
#undef X

static uint32_t core_bit(const char *name) {
    static const struct { const char *n; uint32_t b; } map[] = {
        { "up", TC_BTN_UP }, { "down", TC_BTN_DOWN }, { "left", TC_BTN_LEFT }, { "right", TC_BTN_RIGHT }, { "a", TC_BTN_A }, { "b", TC_BTN_B },
        { "x", TC_BTN_X }, { "y", TC_BTN_Y }, { "start", TC_BTN_START }, { "select", TC_BTN_SELECT }, { "menu", TC_BTN_MENU } };
    for (unsigned i = 0; i < sizeof map / sizeof map[0]; i++) if (!strcmp(map[i].n, name)) return map[i].b;
    return 0;
}

#if T9_BTN_MCP23017
enum { I2C_TIMEOUT_MS = 10 };
#define RELEASED (T9_BTN_ACTIVE_LOW ? 0xFFFFu : 0u)
static i2c_master_dev_handle_t dev;
static t9_i2c bus;
static uint64_t levels = RELEASED;        /* The last successful read. A failed read causes no false press or release. */

static int i2c_write(void *ctx, const uint8_t *data, size_t n) { return i2c_master_transmit(ctx, data, n, I2C_TIMEOUT_MS) == ESP_OK ? 0 : -1; }
static int i2c_write_read(void *ctx, const uint8_t *w, size_t wn, uint8_t *r, size_t rn) { return i2c_master_transmit_receive(ctx, w, wn, r, rn, I2C_TIMEOUT_MS) == ESP_OK ? 0 : -1; }

void t9_buttons_init(void) {
    const i2c_master_bus_config_t bc = { .i2c_port = -1 , .sda_io_num = T9_BTN_MCP_SDA, .scl_io_num = T9_BTN_MCP_SCL, .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7 };   /* the pull-ups of the I2C lines are on the board (4.7 kOhm) */
    const i2c_device_config_t dc = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = T9_BTN_MCP_ADDR, .scl_speed_hz = T9_BTN_MCP_HZ };
    i2c_master_bus_handle_t b;
    uint16_t pull = 0;
    for (int i = 0; i < T9_NBUTTONS; i++) pull |= 1u << btn[i].pin;
    if (i2c_new_master_bus(&bc, &b) != ESP_OK || i2c_master_bus_add_device(b, &dc, &dev) != ESP_OK) { ESP_LOGE("buttons", "I2C bus for the expander failed: no buttons"); return; }
    bus = (t9_i2c){ dev, i2c_write, i2c_write_read };
    if (t9_mcp23017_init(&bus, pull)) { ESP_LOGE("buttons", "the MCP23017 at 0x%02x does not answer: no buttons", T9_BTN_MCP_ADDR); dev = NULL; }
}

int bu_expander_out(int bit, int level) { return dev && !t9_mcp23017_output(&bus, bit, level) ? 0 : -1; }

static uint64_t read_levels(void) {
    uint16_t w;
    if (dev && !t9_mcp23017_read(&bus, &w)) levels = w;
    return levels;
}
#else
#include "driver/gpio.h"
void t9_buttons_init(void) {
    for (int i = 0; i < T9_NBUTTONS; i++) {
        const int pin = btn[i].pin;
        gpio_config_t c = { .pin_bit_mask = 1ULL << pin, .mode = GPIO_MODE_INPUT,
            .pull_up_en = (T9_BTN_INTERNAL_PULL(pin) && T9_BTN_ACTIVE_LOW) ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
            .pull_down_en = (T9_BTN_INTERNAL_PULL(pin) && !T9_BTN_ACTIVE_LOW) ? GPIO_PULLDOWN_ENABLE : GPIO_PULLDOWN_DISABLE };
        gpio_config(&c);
    }
}

__attribute__((weak)) int bu_expander_out(int bit, int level) { (void)bit; (void)level; return -1; }

static uint64_t read_levels(void) {
    uint64_t w = 0;
    for (int i = 0; i < T9_NBUTTONS; i++) w |= (uint64_t)(gpio_get_level(btn[i].pin) != 0) << btn[i].pin;
    return w;
}
#endif

uint32_t t9_buttons_mask(void) {
    const uint64_t w = read_levels();
    uint32_t m = 0;
    for (int i = 0; i < T9_NBUTTONS; i++)
        if ((((w >> btn[i].pin) & 1) == 0) == (T9_BTN_ACTIVE_LOW != 0)) m |= core_bit(btn[i].name);
    return m;
}
