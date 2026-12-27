/* AXS15231B LCD over QSPI. Frames are sent whole because partial writes are unreliable (source: README of dimitrihilverda/glucose-display). QSPI protocol, reset timing and vendor init table: Espressif esp_lcd_axs15231b (github.com/espressif/esp-iot-solution, components/display/lcd/esp_lcd_axs15231b, Apache-2.0). The values of short_init: Arduino_GFX library (github.com/moononournation/Arduino_GFX, Arduino_AXS15231B.h, BSD-style license). */
#include <string.h>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "panels.h"
#include "bu.h"

static const char *TAG = "axs15231b";
typedef struct { uint8_t cmd, n; uint16_t delay_ms; const uint8_t *d; } step;
#define P(...) (const uint8_t[]){ __VA_ARGS__ }

static const step short_init[] = {                    /* The values of 0xA0 are from axs15231b_320480_type1_init_operations of Arduino_GFX, except bytes 11 and 12: 0x00 here, 0x3F there. The other vendor commands of that table are left out. 0x11 is sleep out, 0x29 is display on. */
    { 0xA0, 17, 0, P(0xC0, 0x10, 0x00, 0x02, 0x00, 0x00, 0x04, 0x3F, 0x20, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00) },
    { 0x11, 0, 200, NULL }, { 0x29, 0, 100, NULL },
};
static const step vendor[] = {                        /* The vendor init table is vendor_specific_init_default of Espressif's esp_lcd_axs15231b (Apache-2.0). Its last two commands (all pixels off) are left out because they blank the first frame. */
    { 0xBB, 8, 0, P(0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5A, 0xA5) },
    { 0xA0, 17, 0, P(0x00, 0x10, 0x00, 0x02, 0x00, 0x00, 0x64, 0x3F, 0x20, 0x05, 0x3F, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00) },
    { 0xA2, 31, 0, P(0x30, 0x04, 0x0A, 0x3C, 0xEC, 0x54, 0xC4, 0x30, 0xAC, 0x28, 0x7F, 0x7F, 0x7F, 0x20, 0xF8, 0x10, 0x02, 0xFF, 0xFF, 0xF0, 0x90, 0x01, 0x32, 0xA0, 0x91, 0xC0, 0x20, 0x7F, 0xFF, 0x00, 0x54) },
    { 0xD0, 30, 0, P(0x30, 0xAC, 0x21, 0x24, 0x08, 0x09, 0x10, 0x01, 0xAA, 0x14, 0xC2, 0x00, 0x22, 0x22, 0xAA, 0x03, 0x10, 0x12, 0x40, 0x14, 0x1E, 0x51, 0x15, 0x00, 0x40, 0x10, 0x00, 0x03, 0x3D, 0x12) },
    { 0xA3, 22, 0, P(0xA0, 0x06, 0xAA, 0x08, 0x08, 0x02, 0x0A, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x55, 0x55) },
    { 0xC1, 30, 0, P(0x33, 0x04, 0x02, 0x02, 0x71, 0x05, 0x24, 0x55, 0x02, 0x00, 0x41, 0x00, 0x53, 0xFF, 0xFF, 0xFF, 0x4F, 0x52, 0x00, 0x4F, 0x52, 0x00, 0x45, 0x3B, 0x0B, 0x02, 0x0D, 0x00, 0xFF, 0x40) },
    { 0xC3, 11, 0, P(0x00, 0x00, 0x00, 0x50, 0x03, 0x00, 0x00, 0x00, 0x01, 0x80, 0x01) },
    { 0xC4, 29, 0, P(0x00, 0x24, 0x33, 0x90, 0x50, 0xEA, 0x64, 0x32, 0xC8, 0x64, 0xC8, 0x32, 0x90, 0x90, 0x11, 0x06, 0xDC, 0xFA, 0x04, 0x03, 0x80, 0xFE, 0x10, 0x10, 0x00, 0x0A, 0x0A, 0x44, 0x50) },
    { 0xC5, 23, 0, P(0x18, 0x00, 0x00, 0x03, 0xFE, 0x78, 0x33, 0x20, 0x30, 0x10, 0x88, 0xDE, 0x0D, 0x08, 0x0F, 0x0F, 0x01, 0x78, 0x33, 0x20, 0x10, 0x10, 0x80) },
    { 0xC6, 20, 0, P(0x05, 0x0A, 0x05, 0x0A, 0x00, 0xE0, 0x2E, 0x0B, 0x12, 0x22, 0x12, 0x22, 0x01, 0x00, 0x00, 0x3F, 0x6A, 0x18, 0xC8, 0x22) },
    { 0xC7, 20, 0, P(0x50, 0x32, 0x28, 0x00, 0xA2, 0x80, 0x8F, 0x00, 0x80, 0xFF, 0x07, 0x11, 0x9F, 0x6F, 0xFF, 0x26, 0x0C, 0x0D, 0x0E, 0x0F) },
    { 0xC9, 4, 0, P(0x33, 0x44, 0x44, 0x01) },
    { 0xCF, 27, 0, P(0x34, 0x1E, 0x88, 0x58, 0x13, 0x18, 0x56, 0x18, 0x1E, 0x68, 0xF7, 0x00, 0x65, 0x0C, 0x22, 0xC4, 0x0C, 0x77, 0x22, 0x44, 0xAA, 0x55, 0x04, 0x04, 0x12, 0xA0, 0x08) },
    { 0xD5, 30, 0, P(0x3E, 0x3E, 0x88, 0x00, 0x44, 0x04, 0x78, 0x33, 0x20, 0x78, 0x33, 0x20, 0x04, 0x28, 0xD3, 0x47, 0x03, 0x03, 0x03, 0x03, 0x86, 0x00, 0x00, 0x00, 0x30, 0x52, 0x3F, 0x40, 0x40, 0x96) },
    { 0xD6, 30, 0, P(0x10, 0x32, 0x54, 0x76, 0x98, 0xBA, 0xDC, 0xFE, 0x95, 0x00, 0x01, 0x83, 0x75, 0x36, 0x20, 0x75, 0x36, 0x20, 0x3F, 0x03, 0x03, 0x03, 0x10, 0x10, 0x00, 0x04, 0x51, 0x20, 0x01, 0x00) },
    { 0xD7, 19, 0, P(0x0A, 0x08, 0x0E, 0x0C, 0x1E, 0x18, 0x19, 0x1F, 0x00, 0x1F, 0x1A, 0x1F, 0x3E, 0x3E, 0x04, 0x00, 0x1F, 0x1F, 0x1F) },
    { 0xD8, 12, 0, P(0x0B, 0x09, 0x0F, 0x0D, 0x1E, 0x18, 0x19, 0x1F, 0x01, 0x1F, 0x1A, 0x1F) },
    { 0xD9, 13, 0, P(0x00, 0x0D, 0x0F, 0x09, 0x0B, 0x1F, 0x18, 0x19, 0x1F, 0x01, 0x1E, 0x1A, 0x1F) },
    { 0xDD, 12, 0, P(0x0C, 0x0E, 0x08, 0x0A, 0x1F, 0x18, 0x19, 0x1F, 0x00, 0x1E, 0x1A, 0x1F) },
    { 0xDF, 8, 0, P(0x44, 0x73, 0x4B, 0x69, 0x00, 0x0A, 0x02, 0x90) },
    { 0xE0, 17, 0, P(0x19, 0x20, 0x0A, 0x13, 0x0E, 0x09, 0x12, 0x28, 0xD4, 0x24, 0x0C, 0x35, 0x13, 0x31, 0x36, 0x2F, 0x03) },
    { 0xE1, 17, 0, P(0x38, 0x20, 0x09, 0x12, 0x0E, 0x08, 0x12, 0x28, 0xC5, 0x24, 0x0C, 0x34, 0x12, 0x31, 0x36, 0x2F, 0x27) },
    { 0xE2, 17, 0, P(0x19, 0x20, 0x0A, 0x11, 0x09, 0x06, 0x11, 0x25, 0xD4, 0x22, 0x0B, 0x33, 0x12, 0x2D, 0x32, 0x2F, 0x03) },
    { 0xE3, 17, 0, P(0x38, 0x20, 0x0A, 0x11, 0x09, 0x06, 0x11, 0x25, 0xC4, 0x21, 0x0A, 0x32, 0x11, 0x2C, 0x32, 0x2F, 0x27) },
    { 0xE4, 17, 0, P(0x19, 0x20, 0x0D, 0x14, 0x0D, 0x08, 0x12, 0x2A, 0xD4, 0x26, 0x0E, 0x35, 0x13, 0x34, 0x39, 0x2F, 0x03) },
    { 0xE5, 17, 0, P(0x38, 0x20, 0x0D, 0x13, 0x0D, 0x07, 0x12, 0x29, 0xC4, 0x25, 0x0D, 0x35, 0x12, 0x33, 0x39, 0x2F, 0x27) },
    { 0xBB, 8, 0, P(0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00) },
    { 0x13, 0, 0, NULL }, { 0x11, 0, 200, NULL }, { 0x29, 0, 200, NULL },
};

enum { OP_CMD = 0x02, OP_COLOR = 0x32, CASET = 0x2A, RAMWR = 0x2C, RAMWRC = 0x3C, BAND = T9_AXS15231B_BAND_ROWS, BL_DUTY_PCT = 100 };
#define CMD_WORD(op, cmd) ((int)(((uint32_t)(op) << 24) | ((uint32_t)(cmd) << 8)))

static esp_lcd_panel_io_handle_t io;
static uint8_t *buf[2];
static SemaphoreHandle_t free_buf;
static int pw, ph, rot;

static bool on_done(esp_lcd_panel_io_handle_t h, esp_lcd_panel_io_event_data_t *e, void *ctx) {
    (void)h; (void)e; (void)ctx;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(free_buf, &woken);
    return woken == pdTRUE;
}

void bu_backlight(const t9_panel_pins *p, int percent) {
    static int ready;
    if (p->bl < 0) return;
    const uint32_t duty = (uint32_t)(1023 * (percent < 1 ? 1 : percent > 100 ? 100 : percent) / 100);
    if (ready) { ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty); ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0); return; }
    ledc_timer_config_t t = { .speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_10_BIT, .timer_num = LEDC_TIMER_0, .freq_hz = p->bl_hz, .clk_cfg = LEDC_AUTO_CLK };
    ledc_channel_config_t c = { .gpio_num = p->bl, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_0, .timer_sel = LEDC_TIMER_0, .duty = duty };
    ready = ledc_timer_config(&t) == ESP_OK && ledc_channel_config(&c) == ESP_OK;
}

static int start_sender(void);

static int reset_panel(const t9_panel_pins *p) {         /* The reset timing (low 10 ms, high 120 ms) is Espressif's. */
    if (p->reset >= 0) {
        gpio_config_t g = { .pin_bit_mask = 1ULL << p->reset, .mode = GPIO_MODE_OUTPUT };
        gpio_config(&g);
        gpio_set_level(p->reset, 1); esp_rom_delay_us(10000);
        gpio_set_level(p->reset, 0); esp_rom_delay_us(10000);
        gpio_set_level(p->reset, 1);
    } else if (p->reset_x >= 0) {
        if (bu_expander_out(p->reset_x, 1)) return -1;
        esp_rom_delay_us(10000);
        bu_expander_out(p->reset_x, 0); esp_rom_delay_us(10000);
        bu_expander_out(p->reset_x, 1);
    } else return -1;
    esp_rom_delay_us(120000);
    return 0;
}

static int init(const t9_panel_pins *p) {
    pw = p->w; ph = p->h; rot = p->rotate;
    for (int i = 0; i < 2; i++) buf[i] = heap_caps_aligned_alloc(4, (size_t)ph * BAND * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    free_buf = xSemaphoreCreateCounting(2, 2);
    if (!buf[0] || !buf[1] || !free_buf || p->cs < 0 || p->d0 < 0) return -1;
    spi_bus_config_t bus = { .sclk_io_num = p->sclk, .data0_io_num = p->d0, .data1_io_num = p->d1, .data2_io_num = p->d2, .data3_io_num = p->d3, .max_transfer_sz = ph * BAND * 2, .flags = SPICOMMON_BUSFLAG_QUAD };
    esp_lcd_panel_io_spi_config_t ic = { .cs_gpio_num = p->cs, .dc_gpio_num = -1, .spi_mode = 3, .pclk_hz = p->hz, .trans_queue_depth = 4, .on_color_trans_done = on_done, .lcd_cmd_bits = 32, .lcd_param_bits = 8, .flags = { .quad_mode = true } };
    if (spi_bus_initialize((spi_host_device_t)p->host, &bus, SPI_DMA_CH_AUTO) != ESP_OK) { ESP_LOGE(TAG, "the SPI bus did not start"); return -1; }
    if (esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)(intptr_t)p->host, &ic, &io) != ESP_OK) { ESP_LOGE(TAG, "the panel IO did not start"); return -1; }
    if (reset_panel(p)) ESP_LOGW(TAG, "no reset line: the panel keeps its last state");
    const step *seq = p->init == 1 ? vendor : short_init;
    const int n = p->init == 1 ? (int)(sizeof vendor / sizeof vendor[0]) : (int)(sizeof short_init / sizeof short_init[0]);
    for (int i = 0; i < n; i++) {
        if (esp_lcd_panel_io_tx_param(io, CMD_WORD(OP_CMD, seq[i].cmd), seq[i].d, seq[i].n) != ESP_OK) { ESP_LOGE(TAG, "init command 0x%02X failed", seq[i].cmd); return -1; }
        if (seq[i].delay_ms) vTaskDelay(pdMS_TO_TICKS(seq[i].delay_ms));
    }
    bu_backlight(p, BL_DUTY_PCT);
    return start_sender();
}

/* The sender task priority is below the column worker (4), so column calls are not delayed. A newer frame replaces the waiting frame. */
enum { TASK_STACK = 3072, TASK_PRIO = 3, TASK_CORE = 1 };
typedef struct { uint8_t *bits; uint16_t ink, paper; } snap;
static snap snaps[2];
static int newest = -1, sending = -1, waiting = -1;
static SemaphoreHandle_t lock;
static TaskHandle_t sender;
static int stride_b, plain_bytes;

static void send_frame(const snap *s) {
    const uint8_t caset[4] = { 0, 0, (uint8_t)((ph - 1) >> 8), (uint8_t)(ph - 1) };
    if (esp_lcd_panel_io_tx_param(io, CMD_WORD(OP_CMD, CASET), caset, 4) != ESP_OK) { ESP_LOGE(TAG, "CASET failed"); return; }
    for (int y0 = 0, k = 0; y0 < pw; y0 += BAND, k++) {
        const int rows = pw - y0 < BAND ? pw - y0 : BAND;
        xSemaphoreTake(free_buf, portMAX_DELAY);
        uint8_t *b = buf[k & 1];
        const size_t n = t9_axs15231b_band(s->bits, pw, ph, stride_b, rot, y0, rows, s->ink, s->paper, b, (size_t)ph * BAND * 2);
        if (!n || esp_lcd_panel_io_tx_color(io, CMD_WORD(OP_COLOR, y0 == 0 ? RAMWR : RAMWRC), b, n) != ESP_OK) { ESP_LOGE(TAG, "a band could not be sent"); xSemaphoreGive(free_buf); return; }
    }
    xSemaphoreTake(free_buf, portMAX_DELAY); xSemaphoreTake(free_buf, portMAX_DELAY);
    xSemaphoreGive(free_buf); xSemaphoreGive(free_buf);
}

static void sender_task(void *arg) {
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        for (;;) {
            xSemaphoreTake(lock, portMAX_DELAY);
            sending = waiting;
            waiting = -1;
            xSemaphoreGive(lock);
            if (sending < 0) break;
            send_frame(&snaps[sending]);
            xSemaphoreTake(lock, portMAX_DELAY);
            sending = -1;
            xSemaphoreGive(lock);
        }
    }
}

static int start_sender(void) {
    plain_bytes = (pw + 7) / 8 * ph;
    stride_b = (pw + 7) / 8;
    for (int i = 0; i < 2; i++) if (!(snaps[i].bits = heap_caps_aligned_alloc(4, (size_t)plain_bytes, MALLOC_CAP_INTERNAL))) return -1;
    lock = xSemaphoreCreateMutex();
    return lock && xTaskCreatePinnedToCore(sender_task, "panel", TASK_STACK, NULL, TASK_PRIO, &sender, TASK_CORE) == pdPASS ? 0 : -1;
}

static void present(const bu_frame *f) {
    const uint16_t ink = t9_rgb565(f->ink | f->paper ? f->ink : 0x000000), paper = t9_rgb565(f->ink | f->paper ? f->paper : 0xFFFFFF);
    if (newest >= 0 && snaps[newest].ink == ink && snaps[newest].paper == paper && !memcmp(snaps[newest].bits, f->bits, (size_t)plain_bytes)) return;
    xSemaphoreTake(lock, portMAX_DELAY);
    const int slot = sending == 0 ? 1 : sending == 1 ? 0 : newest == 0 ? 1 : 0;
    memcpy(snaps[slot].bits, f->bits, (size_t)plain_bytes);
    snaps[slot].ink = ink; snaps[slot].paper = paper;
    newest = waiting = slot;
    xSemaphoreGive(lock);
    xTaskNotifyGive(sender);
}

static void tick(uint32_t now_ms) { (void)now_ms; }

const bu_driver bu_drv_axs15231b = { "axs15231b-35", init, present, tick };
