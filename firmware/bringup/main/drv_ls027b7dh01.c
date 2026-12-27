/* drv_ls027b7dh01.c - LS027B7DH01 over SPI. A frame goes out by queued DMA from one of two buffers: present() encodes the next frame into the buffer the DMA is not reading, waits for the previous transfer
 * only to queue the new one, and returns at once, so the CPU computes the next frame while the bus is busy (the frame time of the board model is max(compute, transfer): boards/tools/board_wire.py, engine/core/sys.c). Power-on order of the datasheet:
 * DISP low, clear the panel memory, THEN DISP high, then the first frame sends every row. Mode 0, MSB first, CS active high with 3 us set-up and 1 us hold, the clock of the board file (`hz`), VCOM flag toggles per transaction
 * (EXTMODE = low), flipped at most every 50 ms (the COM signal is specified for 1-20 Hz); a 2-byte COM-inversion command (M0 = 0, M1 = VCOM) goes out when 500 ms passed without a transaction (the datasheet is not in this repository). Encoding: engine/panels/panel_ls027b7dh01.c. */
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "panels.h"
#include "bu.h"

static spi_device_handle_t dev;
static t9_ls027b7dh01 enc;
static uint8_t *shown, *tx[2];
static spi_transaction_t trans[2];
static int inflight = -1;
static int vcom;
static int64_t last_flip_us;
static uint32_t last_ms;

static void drain(void) {
    spi_transaction_t *done;
    if (inflight >= 0 && spi_device_get_trans_result(dev, &done, portMAX_DELAY) != ESP_OK) ESP_LOGE("ls027b7dh01", "a transfer did not complete");
    inflight = -1;
}

static esp_err_t send(const uint8_t *buf, size_t len) {     /* A polled transfer cannot share the bus with queued transfers. */
    drain();
    spi_transaction_t t = { .length = len * 8, .tx_buffer = buf };
    return spi_device_polling_transmit(dev, &t);
}

static int init(const t9_panel_pins *p) {
    shown = heap_caps_aligned_alloc(4, T9_LS027B7DH01_SHOWN_BYTES(p->w, p->h), MALLOC_CAP_INTERNAL);
    for (int i = 0; i < 2; i++) tx[i] = heap_caps_aligned_alloc(4, T9_LS027B7DH01_MAX(p->w, p->h), MALLOC_CAP_DMA);
    if (!shown || !tx[0] || !tx[1] || t9_ls027b7dh01_init(&enc, shown, p->w, p->h)) return -1;
    gpio_config_t g = { .pin_bit_mask = 1ULL << p->disp, .mode = GPIO_MODE_OUTPUT };
    gpio_config(&g);
    gpio_set_level(p->disp, 0);
    spi_bus_config_t bus = { .mosi_io_num = p->mosi, .miso_io_num = -1, .sclk_io_num = p->sclk, .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = (int)T9_LS027B7DH01_MAX(p->w, p->h) };
    spi_device_interface_config_t dc = { .clock_speed_hz = p->hz, .mode = 0, .spics_io_num = p->cs, .queue_size = 2,
        .flags = p->cs_active_high ? SPI_DEVICE_POSITIVE_CS : 0, .cs_ena_pretrans = 6, .cs_ena_posttrans = 2 };
    if (spi_bus_initialize((spi_host_device_t)p->host, &bus, SPI_DMA_CH_AUTO) != ESP_OK || spi_bus_add_device((spi_host_device_t)p->host, &dc, &dev) != ESP_OK) return -1;
    tx[0][0] = 0x20; tx[0][1] = 0;                               /* 0x20 = M2 (clear all), bit-reversed for MSB-first SPI */
    if (send(tx[0], 2) != ESP_OK) return -1;
    esp_rom_delay_us(1000);                                      /* The clear must finish before the display is switched on. */
    gpio_set_level(p->disp, 1);
    t9_ls027b7dh01_reset(&enc);
    return 0;
}

static int com_state(void) {
    int64_t now = esp_timer_get_time();
    if (now - last_flip_us >= 50000) { vcom ^= 1; last_flip_us = now; }
    return vcom;
}

static void present(const bu_frame *f) {
    const int next = inflight == 0 ? 1 : 0;
    long n = t9_ls027b7dh01_build(&enc, f->bits, tx[next], T9_LS027B7DH01_MAX(f->w, f->h), com_state());
    if (n <= 0) return;
    drain();
    trans[next] = (spi_transaction_t){ .length = (size_t)n * 8, .tx_buffer = tx[next] };
    if (spi_device_queue_trans(dev, &trans[next], portMAX_DELAY) != ESP_OK) { ESP_LOGE("ls027b7dh01", "a frame could not be queued"); return; }
    inflight = next;
    last_ms = (uint32_t)(esp_timer_get_time() / 1000);
}

static void tick(uint32_t now_ms) {
    (void)now_ms;                                                 /* now_ms is not comparable with last_ms: now_ms is taken before present() runs, and a wake from hibernation shifts it. */
    const uint32_t t = (uint32_t)(esp_timer_get_time() / 1000);
    if (t - last_ms < 500) return;
    last_ms = t;
    drain();
    tx[0][0] = (uint8_t)(com_state() ? 0x40 : 0); tx[0][1] = 0;
    send(tx[0], 2);
}

const bu_driver bu_drv_ls027b7dh01 = { "ls027b7dh01", init, present, tick };
