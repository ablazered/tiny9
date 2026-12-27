/* Serial test commands for the receive screen (T9_RX_DEBUG). UART0 takes one command per line. Each answer ends with DONE. */
#include <stdio.h>
#include <string.h>
#include "driver/uart.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "store.h"
#include "run.h"
#include "hib.h"
#include "t9.h"

#ifdef T9_RECEIVER_IMAGE
void t9_receive_debug_press(int which);
void t9_receive_debug_dump(void);
#endif
static char run_key[TC_STORE_KEY_MAX + 1];
static volatile int del_result = 99;

static void list_cb(const char *key, int builtin, const uint8_t *header, uint32_t header_len, uint32_t file_len) { (void)header; (void)header_len; printf("LS %s %u %s\n", key, (unsigned)file_len, builtin ? "builtin" : "user"); }
static void do_run(void) { int r = tc_relaunch(run_key); printf("RUN %s -> %d error=%s\n", run_key, r, tc_run_error() ? tc_run_error() : "-"); }
static void do_saveput(void) { uint32_t v = 0x5a5a1234; tc_save_put(0, &v, 4); printf("SAVEPUT program=%s\n", tc_program_id() ? tc_program_id() : "-"); }
static void do_del(void) { tc_store_scan(); del_result = tc_store_delete(run_key); printf("TCDEL %s -> %d (%s)\n", run_key, del_result, tc_store_message()); }

static void handle(char *line) {
    char key[100];
    if (!strcmp(line, "rx")) tc_defer(tc_host_receive_open);
#ifdef T9_RECEIVER_IMAGE
    else if (!strcmp(line, "rxa")) t9_receive_debug_press(1);
    else if (!strcmp(line, "rxb")) t9_receive_debug_press(2);
    else if (!strcmp(line, "rxstate")) t9_receive_debug_dump();
#endif
    else if (!strncmp(line, "run ", 4) && line[4] && strlen(line + 4) < sizeof run_key) { memcpy(run_key, line + 4, strlen(line + 4) + 1); tc_defer(do_run); }      /* The key is the rest of the line, because a key may hold spaces. */
    else if (sscanf(line, "tcdel %99s", key) == 1) { strcpy(run_key, key); tc_defer(do_del); vTaskDelay(pdMS_TO_TICKS(300)); }
    else if (!strcmp(line, "saveput")) tc_defer(do_saveput);
    else if (!strcmp(line, "ls")) tc_host_store_list(list_cb);
    else if (!strcmp(line, "state")) printf("STATE program=%s frame=%u picture_crc=%08x clock=%d\n", tc_program_id() ? tc_program_id() : "-", (unsigned)tc_frame(), (unsigned)tc_crc32_update(0, tc_screen(), (uint32_t)tc_phys_bytes()), tc_clock());
    else if (!strcmp(line, "mem")) printf("MEM free_heap=%u largest=%u free_psram=%u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    else printf("? %s\n", line);
    printf("DONE\n");
}

static void task(void *arg) {
    char line[110];
    int n = 0;
    uint8_t c;
    (void)arg;
    uart_driver_install(UART_NUM_0, 512, 0, 0, NULL, 0);
    printf("RXDEBUG ready\n");
    for (;;) {
        if (uart_read_bytes(UART_NUM_0, &c, 1, pdMS_TO_TICKS(50)) != 1) continue;
        if (c == '\n' || c == '\r') { if (n) { line[n] = 0; handle(line); n = 0; } }
        else if (n < (int)sizeof line - 1) line[n++] = (char)c;
    }
}

void t9_rx_debug_start(void) { xTaskCreate(task, "rxdbg", 4096, NULL, 3, NULL); }
