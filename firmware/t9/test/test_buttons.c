#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "t9.h"
#include "bu.h"

int fake_log_errors;
int fake_gpio_level[64];
uint64_t fake_gpio_pullup;

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

static int bit_of(const char *name) {
#define X(n, p) if (!strcmp(#n, name)) return p;
    T9_BTN_LIST(X)
#undef X
    return -1;
}

#if T9_BTN_MCP23017
#include "driver/i2c_master.h"
static struct { uint8_t reg[0x16]; uint8_t pointer; int writes, reads, fail; uint16_t held; int configured_addr, sda, scl; uint32_t hz; } chip;

esp_err_t i2c_new_master_bus(const i2c_master_bus_config_t *c, i2c_master_bus_handle_t *b) { chip.sda = c->sda_io_num; chip.scl = c->scl_io_num; *b = (i2c_master_bus_handle_t)&chip; return ESP_OK; }
esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t b, const i2c_device_config_t *c, i2c_master_dev_handle_t *d) { (void)b; chip.configured_addr = c->device_address; chip.hz = c->scl_speed_hz; *d = (i2c_master_dev_handle_t)&chip; return ESP_OK; }

esp_err_t i2c_master_transmit(i2c_master_dev_handle_t d, const uint8_t *w, size_t wn, int t) {
    (void)d; (void)t;
    if (chip.fail) return ESP_FAIL;
    chip.writes++;
    chip.pointer = w[0];
    for (size_t i = 1; i < wn; i++) chip.reg[chip.pointer++] = w[i];
    return ESP_OK;
}

static uint16_t pins(void) {
    const uint16_t pull = (uint16_t)(chip.reg[0x0C] | chip.reg[0x0D] << 8);
    return (uint16_t)(pull & ~chip.held);
}

esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t d, const uint8_t *w, size_t wn, uint8_t *r, size_t rn, int t) {
    (void)d; (void)t; (void)wn;
    if (chip.fail) return ESP_FAIL;
    chip.reads++;
    CHECK(w[0] == 0x12 && rn == 2);
    const uint16_t p = pins();
    r[0] = p & 0xFF; r[1] = p >> 8;
    return ESP_OK;
}

static void hold(const char *name, int down) { const uint16_t m = 1u << bit_of(name); chip.held = down ? chip.held | m : chip.held & ~m; }

int main(void) {
    chip.fail = 1;
    t9_buttons_init();
    CHECK(fake_log_errors == 1 && t9_buttons_mask() == 0 && bu_expander_out(7, 1) == -1);
    chip.fail = 0; fake_log_errors = 0; chip.writes = 0;
    t9_buttons_init();
    CHECK(fake_log_errors == 0);
    CHECK(chip.configured_addr == T9_BTN_MCP_ADDR && chip.sda == T9_BTN_MCP_SDA && chip.scl == T9_BTN_MCP_SCL && chip.hz == T9_BTN_MCP_HZ);
    CHECK(chip.reg[0x0A] == 0x44);
    CHECK(chip.reg[0x04] == 0 && chip.reg[0x05] == 0);
    uint16_t want = 0;
#define X(n, p) want |= 1u << p;
    T9_BTN_LIST(X)
#undef X
    CHECK((chip.reg[0x0C] | chip.reg[0x0D] << 8) == want);
    chip.reads = 0;
    CHECK(t9_buttons_mask() == 0);
    CHECK(chip.reads == 1 && chip.writes == 4);
    hold("up", 1); hold("menu", 1); hold("y", 1);
    CHECK(t9_buttons_mask() == (TC_BTN_UP | TC_BTN_MENU | TC_BTN_Y));
    CHECK(chip.reads == 2);
    hold("up", 0);
    CHECK(t9_buttons_mask() == (TC_BTN_MENU | TC_BTN_Y));
    CHECK(bu_expander_out(7, 1) == 0);
    CHECK((chip.reg[0x14] & 0x80) && !(chip.reg[0x00] & 0x80) && chip.reg[0x00] == 0x7F && chip.reg[0x01] == 0xFF);
    CHECK(bu_expander_out(7, 0) == 0 && !(chip.reg[0x14] & 0x80) && chip.reg[0x00] == 0x7F);
    CHECK(bu_expander_out(7, 1) == 0 && (chip.reg[0x14] & 0x80));
    CHECK(t9_buttons_mask() == (TC_BTN_MENU | TC_BTN_Y));
    chip.fail = 1;
    CHECK(bu_expander_out(7, 0) == -1);
    hold("menu", 0); hold("a", 1);
    CHECK(t9_buttons_mask() == (TC_BTN_MENU | TC_BTN_Y));
    chip.fail = 0;
    CHECK(t9_buttons_mask() == (TC_BTN_Y | TC_BTN_A));
    puts("test_buttons (mcp23017): ok");
    return 0;
}
#else
int main(void) {
    t9_buttons_init();
    for (int i = 0; i < 64; i++) fake_gpio_level[i] = 1;
#define X(n, p) CHECK(!T9_BTN_INTERNAL_PULL(p) || (fake_gpio_pullup >> (p) & 1));
    T9_BTN_LIST(X)
#undef X
    CHECK(t9_buttons_mask() == 0);
    fake_gpio_level[bit_of("a")] = 0; fake_gpio_level[bit_of("menu")] = 0;
    CHECK(t9_buttons_mask() == (TC_BTN_A | TC_BTN_MENU));
    puts("test_buttons (gpio): ok");
    return 0;
}
#endif
