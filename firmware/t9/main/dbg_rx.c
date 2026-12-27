/* Debug shell console input. A high-priority task drains the receive FIFO into a ring buffer, so long engine frames do not overflow the FIFO. */
#include <stdint.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
#include "hal/usb_serial_jtag_ll.h"
#else
#include "hal/uart_ll.h"
#include "soc/uart_reg.h"
#define UART_N CONFIG_ESP_CONSOLE_UART_NUM
#endif
#include "dbg_rx.h"

enum { RING = 4096 };
static uint8_t *ring;                           /* Allocated from the internal heap because static RAM is scarce. */
static volatile uint32_t head, tail;
static volatile uint32_t overflows, dropped;

static void put(const uint8_t *b, uint32_t k) {
    for (uint32_t i = 0; i < k; i++) {
        if (head - tail >= RING) { dropped++; continue; }
        ring[head % RING] = b[i];
        head++;
    }
}

#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
static void rx_task(void *arg) {
    (void)arg;
    for (;;) {
        uint8_t b[64];
        while (usb_serial_jtag_ll_rxfifo_data_available()) put(b, usb_serial_jtag_ll_read_rxfifo(b, sizeof b));
        vTaskDelay(pdMS_TO_TICKS(4));
    }
}
#else
static void rx_task(void *arg) {
    (void)arg;
    uart_dev_t *hw = UART_LL_GET_HW(UART_N);
    for (;;) {
        if (uart_ll_get_intraw_mask(hw) & UART_INTR_RXFIFO_OVF) { overflows++; uart_ll_clr_intsts_mask(hw, UART_INTR_RXFIFO_OVF); }
        uint32_t n = uart_ll_get_rxfifo_len(hw);
        while (n) {
            uint8_t b[32];
            const uint32_t k = n < sizeof b ? n : sizeof b;
            uart_ll_read_rxfifo(hw, b, k);
            put(b, k);
            n = uart_ll_get_rxfifo_len(hw);
        }
        vTaskDelay(pdMS_TO_TICKS(4));
    }
}
#endif

void t9_dbg_rx_start(void) {
    ring = heap_caps_malloc(RING, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!ring) return;
    xTaskCreatePinnedToCore(rx_task, "dbgrx", 2048, NULL, 7, NULL, 0);
}

int t9_dbg_rx_getc(void) {
    if (!ring || tail == head) return -1;
    const uint8_t c = ring[tail % RING];
    tail++;
    return c;
}

uint32_t t9_dbg_rx_overflows(void) { return overflows; }
uint32_t t9_dbg_rx_dropped(void) { return dropped; }
