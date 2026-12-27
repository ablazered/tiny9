#include "driver/i2s_std.h"
#include "esp_log.h"
#include "bu.h"

void bu_beep(void) {
#ifdef T9_AUDIO_I2S
    i2s_chan_handle_t tx;
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG((i2s_port_t)T9_AUDIO_I2S, I2S_ROLE_MASTER);
    if (i2s_new_channel(&cc, &tx, NULL) != ESP_OK) { ESP_LOGE("beep", "no I2S channel"); return; }
    i2s_std_config_t sc = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(T9_AUDIO_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = { .mclk = I2S_GPIO_UNUSED, .bclk = T9_AUDIO_BCLK, .ws = T9_AUDIO_WS, .dout = T9_AUDIO_DOUT, .din = I2S_GPIO_UNUSED },
    };
    if (i2s_channel_init_std_mode(tx, &sc) != ESP_OK || i2s_channel_enable(tx) != ESP_OK) { ESP_LOGE("beep", "I2S init failed"); i2s_del_channel(tx); return; }
    static int32_t buf[256];
    const int half = T9_AUDIO_RATE / 880 / 2;
    for (int n = 0, t = 0; n < T9_AUDIO_RATE * 3 / 10 / 256; n++) {
        for (int i = 0; i < 256; i++, t++) buf[i] = ((t / half) & 1) ? 0x08000000 : -0x08000000;   /* Raise the amplitude with care: the amplifier has 9 dB of gain. */
        size_t w;
        i2s_channel_write(tx, buf, sizeof buf, &w, 1000);
    }
    i2s_channel_disable(tx);
    i2s_del_channel(tx);
#endif
}
