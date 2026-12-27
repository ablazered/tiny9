/* ST7305 reflective LCD driver over 4-wire SPI, for panels mounted landscape. The init table of the 4.2 inch panel is RLCD_Init of the Waveshare example ESP32-S3-RLCD-4.2, display_bsp.cpp (Apache-2.0), with one change: B2h is 0x12 instead of 0x02, for 51 Hz instead of 25.5 Hz. The same table is in esphome/esphome, components/st7305/models/waveshare.py. The init table of the 2.9 inch panel is from github.com/ziustc/u8g2_st7305_168x384_f_4w_hw_spi, u8x8_d_st7305.c. Registers: the ST7305 datasheet v0.2 (files.waveshare.com/wiki/common/ST_7305_V0_2.pdf). */
#include <string.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "panels.h"
#include "bu.h"

typedef struct { uint8_t cmd, n; uint16_t delay_ms; uint8_t d[10]; } step;
typedef struct { const char *panel; const step *seq; int n; int col0, row0, ink_set; } variant;

static const step seq42[] = {
    { 0xD6, 2, 0, { 0x17, 0x02 } },
    { 0xD1, 1, 0, { 0x01 } },
    { 0xC0, 2, 0, { 0x11, 0x04 } },
    { 0xC1, 4, 0, { 0x69, 0x69, 0x69, 0x69 } }, { 0xC2, 4, 0, { 0x19, 0x19, 0x19, 0x19 } },
    { 0xC4, 4, 0, { 0x4B, 0x4B, 0x4B, 0x4B } }, { 0xC5, 4, 0, { 0x19, 0x19, 0x19, 0x19 } },
    { 0xD8, 2, 0, { 0x80, 0xE9 } },                                           /* oscillator: 51 Hz max in HPM (high power mode) */
    { 0xB2, 1, 0, { 0x12 } },                                                 /* frame rate: HPM 51 Hz, LPM 1 Hz */
    { 0xB3, 10, 0, { 0xE5, 0xF6, 0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45 } },
    { 0xB4, 8, 0, { 0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45 } },
    { 0x62, 3, 0, { 0x32, 0x03, 0x1F } },
    { 0xB7, 1, 0, { 0x13 } },
    { 0xB0, 1, 0, { 0x64 } },                                                 /* gate lines: 400 */
    { 0x11, 0, 200, { 0 } },
    { 0xC9, 1, 0, { 0x00 } },
    { 0x36, 1, 0, { 0x48 } },                                                 /* MADCTL: MX = 1, DO = 1 */
    { 0x3A, 1, 0, { 0x11 } },                                                 /* data format: 3 write operations per 24 pixels */
    { 0xB9, 1, 0, { 0x20 } },
    { 0xB8, 1, 0, { 0x29 } },
    { 0x21, 0, 0, { 0 } },                                                    /* inversion on: a 0 bit in RAM is black */
    { 0x2A, 2, 0, { 0x12, 0x2A } }, { 0x2B, 2, 0, { 0x00, 0xC7 } },
    { 0x35, 1, 0, { 0x00 } },                                                 /* TE line on (not wired) */
    { 0xD0, 1, 0, { 0xFF } },
    { 0x38, 0, 0, { 0 } },
    { 0x29, 0, 0, { 0 } },
};
static const step seq29[] = {
    { 0xD6, 2, 0, { 0x13, 0x02 } }, { 0xD1, 1, 0, { 0x01 } }, { 0xC0, 2, 0, { 0x12, 0x0A } },
    { 0xC1, 4, 0, { 0x3C, 0x3E, 0x3C, 0x3C } }, { 0xC2, 4, 0, { 0x23, 0x21, 0x23, 0x23 } },
    { 0xC4, 4, 0, { 0x5A, 0x5C, 0x5A, 0x5A } }, { 0xC5, 4, 0, { 0x37, 0x35, 0x37, 0x37 } },
    { 0xD8, 2, 0, { 0xA6, 0xE9 } },                                           /* The panel maker's oscillator setting: 32 Hz maximum in high power mode (B2h = 0x12). */
    { 0xB2, 1, 0, { 0x12 } },
    { 0xB3, 10, 0, { 0xE5, 0xF6, 0x17, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x71 } },
    { 0xB4, 8, 0, { 0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45 } },
    { 0x62, 3, 0, { 0x32, 0x03, 0x1F } }, { 0xB7, 1, 0, { 0x13 } }, { 0xB0, 1, 0, { 0x60 } },   /* gate lines: 384 */
    { 0x11, 0, 120, { 0 } },
    { 0xC9, 1, 0, { 0x00 } }, { 0x36, 1, 0, { 0x48 } }, { 0x3A, 1, 0, { 0x11 } }, { 0xB9, 1, 0, { 0x20 } }, { 0xB8, 1, 0, { 0x29 } },
    { 0x20, 0, 0, { 0 } },                                                    /* inversion off: a 1 bit in RAM is black */
    { 0x2A, 2, 0, { 0x17, 0x24 } }, { 0x2B, 2, 0, { 0x00, 0xBF } },           /* 14 bands x 12 = 168 lines, 192 rows x 2 = 384 columns */
    { 0x35, 1, 0, { 0x00 } }, { 0xD0, 1, 0, { 0xFF } },
    { 0x38, 0, 0, { 0 } },
    { 0x29, 0, 0, { 0 } },
    { 0xBB, 1, 0, { 0x4F } },                                                 /* Clear RAM to 0 (the panel maker's last step). */
};
static const variant v42 = { "st7305-42", seq42, sizeof seq42 / sizeof seq42[0], 0x12, 0x00, 0 };
static const variant v29 = { "st7305-29", seq29, sizeof seq29 / sizeof seq29[0], 0x17, 0x00, 1 };

static spi_device_handle_t dev;
static t9_st7305 enc;
static uint32_t *shown;
static uint8_t *tx[2];
static spi_transaction_t trans[2];
static int inflight = -1, dc_pin;

static void drain(void) {
    spi_transaction_t *done;
    if (inflight >= 0 && spi_device_get_trans_result(dev, &done, portMAX_DELAY) != ESP_OK) ESP_LOGE("st7305", "a transfer did not complete");
    inflight = -1;
}

static void send(int dc, const uint8_t *buf, size_t n) {       /* Polled transfer. Call only while the bus is idle. */
    spi_transaction_t t = { .length = n * 8 };
    if (n <= 4) memcpy(t.tx_data, buf, n), t.flags = SPI_TRANS_USE_TXDATA; else t.tx_buffer = buf;
    gpio_set_level(dc_pin, dc);
    spi_device_polling_transmit(dev, &t);
}
static void command(uint8_t cmd, const uint8_t *par, int n) { send(0, &cmd, 1); if (n) send(1, par, (size_t)n); }

__attribute__((weak)) int bu_expander_out(int bit, int level) { (void)bit; (void)level; return -1; }

static int reset_line(const t9_panel_pins *p, int level) {
    if (p->reset >= 0) { gpio_set_level(p->reset, level); return 0; }
    return p->reset_x >= 0 ? bu_expander_out(p->reset_x, level) : -1;
}

static int init(const t9_panel_pins *p, const variant *v) {
    dc_pin = p->dc;
    shown = heap_caps_aligned_alloc(4, T9_ST7305_BYTES(p->w, p->h), MALLOC_CAP_INTERNAL);
    for (int i = 0; i < 2; i++) tx[i] = heap_caps_aligned_alloc(4, T9_ST7305_BYTES(p->w, p->h), MALLOC_CAP_DMA);
    if (!shown || !tx[0] || !tx[1] || p->dc < 0 || t9_st7305_init(&enc, shown, p->w, p->h, v->col0, v->row0, v->ink_set)) return -1;
    gpio_config_t g = { .pin_bit_mask = 1ULL << p->dc, .mode = GPIO_MODE_OUTPUT };
    if (p->reset >= 0) g.pin_bit_mask |= 1ULL << p->reset;
    gpio_config(&g);
    spi_bus_config_t bus = { .mosi_io_num = p->mosi, .miso_io_num = -1, .sclk_io_num = p->sclk, .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = (int)T9_ST7305_BYTES(p->w, p->h) };
    spi_device_interface_config_t dc = { .clock_speed_hz = p->hz, .mode = 0, .spics_io_num = p->cs, .queue_size = 2, .flags = p->cs_active_high ? SPI_DEVICE_POSITIVE_CS : 0 };
    if (spi_bus_initialize((spi_host_device_t)p->host, &bus, SPI_DMA_CH_AUTO) != ESP_OK || spi_bus_add_device((spi_host_device_t)p->host, &dc, &dev) != ESP_OK) return -1;
    if (!reset_line(p, 1)) {                                   /* The reset timing is from the Waveshare example: high 50 ms, low 20 ms, high 50 ms. */
        esp_rom_delay_us(50000);
        reset_line(p, 0); esp_rom_delay_us(20000);
        reset_line(p, 1); esp_rom_delay_us(50000);
    } else {
        command(0x01, NULL, 0);
        esp_rom_delay_us(120000);
    }
    for (int i = 0; i < v->n; i++) {
        command(v->seq[i].cmd, v->seq[i].d, v->seq[i].n);
        if (v->seq[i].delay_ms) esp_rom_delay_us((uint32_t)v->seq[i].delay_ms * 1000);
    }
    t9_st7305_reset(&enc);
    return 0;
}
static int init42(const t9_panel_pins *p) { return init(p, &v42); }
static int init29(const t9_panel_pins *p) { return init(p, &v29); }

static void present(const bu_frame *f) {
    const int next = inflight == 0 ? 1 : 0;
    t9_st7305_window w;
    long n = t9_st7305_build(&enc, f->bits, f->stride, tx[next], T9_ST7305_BYTES(f->w, f->h), &w);
    if (n <= 0) return;
    drain();
    command(0x2A, w.caset, 2); command(0x2B, w.raset, 2);
    uint8_t ramwr = 0x2C;
    send(0, &ramwr, 1);
    gpio_set_level(dc_pin, 1);
    trans[next] = (spi_transaction_t){ .length = (size_t)n * 8, .tx_buffer = tx[next] };
    if (spi_device_queue_trans(dev, &trans[next], portMAX_DELAY) != ESP_OK) { ESP_LOGE("st7305", "a window could not be queued"); t9_st7305_reset(&enc); return; }
    inflight = next;
}

static void tick(uint32_t now_ms) { (void)now_ms; }

const bu_driver bu_drv_st7305_42 = { "st7305-42", init42, present, tick }, bu_drv_st7305_29 = { "st7305-29", init29, present, tick };
