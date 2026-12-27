#include "driver/i2c_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_io_i2c.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_ssd1306.h"
#include "esp_log.h"
#include "panels.h"
#include "bu.h"

static esp_lcd_panel_handle_t panel;
static uint8_t *pages;

static int init(const t9_panel_pins *p) {
    pages = heap_caps_malloc((size_t)p->w * (size_t)((p->h + 7) / 8), MALLOC_CAP_DMA);
    i2c_master_bus_config_t bc = { .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7, .i2c_port = p->host, .sda_io_num = p->sda, .scl_io_num = p->scl, .flags.enable_internal_pullup = true };
    i2c_master_bus_handle_t bus;
    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_i2c_config_t ic = { .dev_addr = (uint32_t)p->addr, .scl_speed_hz = (uint32_t)p->hz, .control_phase_bytes = 1, .lcd_cmd_bits = 8, .lcd_param_bits = 8, .dc_bit_offset = 6 };
    esp_lcd_panel_ssd1306_config_t sc = { .height = (uint8_t)p->h };
    esp_lcd_panel_dev_config_t pc = { .bits_per_pixel = 1, .reset_gpio_num = p->reset, .vendor_config = &sc };
    if (!pages || i2c_new_master_bus(&bc, &bus) != ESP_OK || esp_lcd_new_panel_io_i2c(bus, &ic, &io) != ESP_OK || esp_lcd_new_panel_ssd1306(io, &pc, &panel) != ESP_OK) return -1;
    if (esp_lcd_panel_reset(panel) != ESP_OK || esp_lcd_panel_init(panel) != ESP_OK) return -1;
    return esp_lcd_panel_disp_on_off(panel, true) == ESP_OK ? 0 : -1;
}

static void present(const bu_frame *f) {
    if (!t9_ssd1306_pages(f->bits, f->w, f->h, f->stride, pages, (size_t)f->w * (size_t)((f->h + 7) / 8))) return;
    esp_lcd_panel_draw_bitmap(panel, 0, 0, f->w, f->h, pages);
}

static void tick(uint32_t now_ms) { (void)now_ms; }

const bu_driver bu_drv_oled = { "ssd1306", init, present, tick };
