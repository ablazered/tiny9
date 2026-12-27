#include "esp_err.h"
#include "sdkconfig.h"
#include "esp_rom_spiflash.h"

esp_err_t __real_bootloader_flash_xmc_startup(void);

/* Unknown XMC models pass, but known families 0x40, 0x41 and 0x50 fail. device_id bytes: vendor, family, capacity. */
esp_err_t __wrap_bootloader_flash_xmc_startup(void) {
#if CONFIG_BOOTLOADER_FLASH_XMC_SUPPORT
    esp_err_t r = __real_bootloader_flash_xmc_startup();
    unsigned family = (g_rom_flashchip.device_id >> 8) & 0xff;
    return (r != ESP_OK && family != 0x40 && family != 0x41 && family != 0x50) ? ESP_OK : r;
#else
    return ESP_OK;
#endif
}
