/* ES8311 audio codec, I2S slave, MCLK = 256 x sample rate. The register sequence is that of Espressif's esp_codec_dev (https://github.com/espressif/esp_codec_dev, device/es8311/es8311.c, Apache-2.0), with the reset of es8311_init in esp-bsp (components/es8311/es8311.c). */
#ifndef T9_ES8311_H
#define T9_ES8311_H
#include "mcp23017.h"

/* Resets and configures the codec for 8000 to 48000 Hz. MCLK and the I2S clocks must be running. Returns 0, or -1 if the codec does not answer. */
int t9_es8311_open(const t9_i2c *bus, int rate, void (*delay_ms)(int ms));
int t9_es8311_mute(const t9_i2c *bus, int on);
/* The suspend sequence is es8311_suspend of Espressif's esp_codec_dev (Apache-2.0). */
int t9_es8311_close(const t9_i2c *bus);
#endif
