/* Restarts into the Wi-Fi receiver image ("rx"). The receiver erases otadata, so a reset boots the engine again. */
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "t9.h"

#ifdef T9_RECEIVER
static const esp_partition_t *receiver(void) { return esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, "rx"); }
int tc_host_can_receive(void) { return receiver() != NULL; }
/* esp_ota_set_boot_partition reads flash with the cache frozen. The calling task needs a stack in internal RAM, not in PSRAM like the engine's. */
static void switch_task(void *arg) {
    (void)arg;
    const esp_partition_t *rx = receiver();
    for (int i = 0; i < 40 && !t9_saves_idle(); i++) vTaskDelay(pdMS_TO_TICKS(50));
    if (!rx || esp_ota_set_boot_partition(rx)) { ESP_LOGE("receive", "the receiver image cannot be selected"); vTaskDelete(NULL); }
    esp_restart();
}
void tc_host_receive_open(void) {
    if (xTaskCreate(switch_task, "rxswitch", 4096, NULL, 6, NULL) != pdPASS) ESP_LOGE("receive", "no memory to start the receiver");
}
#else
int tc_host_can_receive(void) { return 0; }
void tc_host_receive_open(void) {}
#endif
