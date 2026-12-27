/* Memory card at /sd (keys "s/"), FAT12/16/32 only. SPI without chip select (the CS pin may be on an expander): CS stays low after power-up. The SD specification asks for 74 or more clocks with CS high before the first command, then CMD0 with CS low puts the card in SPI mode. */
#include "t9.h"
#include "user_store.h"
#if T9_SD
#include "driver/gpio.h"
#include "driver/sdspi_host.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "bu.h"

static const char *TAG = "sd";

static void cs(int level) {
    if (T9_SD_CS_GPIO >= 0) gpio_set_level(T9_SD_CS_GPIO, level);
    else bu_expander_out(T9_SD_CS_EXPANDER, level);
}

static void power_up_clocks(void) {               /* The card needs at least 74 clocks at power-up with MOSI and CS high. Call this before the SPI bus is set up on these pins. */
    const gpio_config_t c = { .pin_bit_mask = 1ULL << T9_SD_SCLK | 1ULL << T9_SD_MOSI | (T9_SD_CS_GPIO >= 0 ? 1ULL << T9_SD_CS_GPIO : 0), .mode = GPIO_MODE_OUTPUT };
    gpio_config(&c);
    gpio_set_level(T9_SD_MOSI, 1);
    cs(1);
    for (int i = 0; i < 80; i++) { gpio_set_level(T9_SD_SCLK, 0); esp_rom_delay_us(5); gpio_set_level(T9_SD_SCLK, 1); esp_rom_delay_us(5); }
}

void t9_sd_mount(void) {
    power_up_clocks();
    const spi_bus_config_t bus = { .mosi_io_num = T9_SD_MOSI, .miso_io_num = T9_SD_MISO, .sclk_io_num = T9_SD_SCLK, .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 4096 };
    if (spi_bus_initialize((spi_host_device_t)T9_SD_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) { ESP_LOGE(TAG, "the SPI bus of the card did not start"); return; }
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = T9_SD_HOST;
    host.max_freq_khz = T9_SD_KHZ;
    sdspi_device_config_t dev = SDSPI_DEVICE_CONFIG_DEFAULT();
    dev.host_id = (spi_host_device_t)T9_SD_HOST;
    dev.gpio_cs = T9_SD_CS_GPIO >= 0 ? (gpio_num_t)T9_SD_CS_GPIO : SDSPI_SLOT_NO_CS;
    if (T9_SD_CS_GPIO < 0) cs(0);
    const esp_vfs_fat_mount_config_t cfg = { .format_if_mount_failed = false, .max_files = 4, .allocation_unit_size = 16 * 1024 };
    sdmmc_card_t *card = NULL;
    const esp_err_t e = esp_vfs_fat_sdspi_mount("/sd", &host, &dev, &cfg, &card);
    if (e != ESP_OK) {
        ESP_LOGI(TAG, "no memory card (%s)", esp_err_to_name(e));
        if (T9_SD_CS_GPIO < 0) cs(1);
        spi_bus_free((spi_host_device_t)T9_SD_HOST);
        return;
    }
    ESP_LOGI(TAG, "memory card %s, %llu MB", card->cid.name, (unsigned long long)card->csd.capacity * card->csd.sector_size / (1024 * 1024));
    t9_user_add_volume('s', "/sd");
}
#else
void t9_sd_mount(void) {}
#endif
