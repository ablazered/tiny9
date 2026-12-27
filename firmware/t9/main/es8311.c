/* Register names are as in esp_codec_dev's es8311_reg.h. */
#include "es8311.h"

enum { R_RESET = 0x00, R_CLK1 = 0x01, R_CLK2 = 0x02, R_CLK3 = 0x03, R_CLK4 = 0x04, R_CLK5 = 0x05, R_CLK6 = 0x06, R_CLK7 = 0x07, R_CLK8 = 0x08, R_SDPIN = 0x09, R_SDPOUT = 0x0A,
       R_SYS0B = 0x0B, R_SYS0C = 0x0C, R_SYS0D = 0x0D, R_SYS0E = 0x0E, R_SYS10 = 0x10, R_SYS11 = 0x11, R_SYS12 = 0x12, R_SYS13 = 0x13, R_SYS14 = 0x14,
       R_ADC15 = 0x15, R_ADC16 = 0x16, R_ADC17 = 0x17, R_ADC1B = 0x1B, R_ADC1C = 0x1C, R_DAC31 = 0x31, R_DAC32 = 0x32, R_DAC37 = 0x37, R_GPIO44 = 0x44, R_GP45 = 0x45 };
enum { DAC_VOL_0DB = 0xBF,     /* DAC volume code for 0 dB, on es8311_set_vol's scale. The steps are 0.5 dB: 0x00 = -95.5 dB, 0xFF = +32 dB. */
       MIC_GAIN = 0x24,        /* PGA gain code 4 (24 dB), the value es8311_open writes, for an electret microphone. */
       ADC_VOL = 0xBF };

static int wr(const t9_i2c *b, uint8_t reg, uint8_t v) { const uint8_t m[2] = { reg, v }; return b->write(b->ctx, m, sizeof m); }
static int rd(const t9_i2c *b, uint8_t reg, uint8_t *v) { return b->write_read(b->ctx, &reg, 1, v, 1); }

#define TRY(x) do { if (x) return -1; } while (0)

int t9_es8311_open(const t9_i2c *b, int rate, void (*delay_ms)(int ms)) {
    if (rate < 8000 || rate > 48000) return -1;
    /* The reset is from esp-bsp es8311_init. */
    TRY(wr(b, R_RESET, 0x1F));
    delay_ms(20);
    TRY(wr(b, R_RESET, 0x00));
    /* From esp_codec_dev es8311_open. */
    TRY(wr(b, R_GPIO44, 0x08));                 /* Written twice: the first write after reset sometimes fails (the driver's comment). */
    TRY(wr(b, R_GPIO44, 0x08));
    TRY(wr(b, R_CLK1, 0x30));
    TRY(wr(b, R_CLK2, 0x00));
    TRY(wr(b, R_CLK3, 0x10));
    TRY(wr(b, R_ADC16, MIC_GAIN));
    TRY(wr(b, R_CLK4, 0x10));
    TRY(wr(b, R_CLK5, 0x00));
    TRY(wr(b, R_SYS0B, 0x00));
    TRY(wr(b, R_SYS0C, 0x00));
    TRY(wr(b, R_SYS10, 0x1F));
    TRY(wr(b, R_SYS11, 0x7F));
    TRY(wr(b, R_RESET, 0x80));                  /* power on, slave mode (bit 6 = 0): the ESP32 is the I2S master */
    TRY(wr(b, R_CLK1, 0x3F));
    uint8_t v;
    TRY(rd(b, R_CLK6, &v));
    TRY(wr(b, R_CLK6, v & ~0x20));
    TRY(wr(b, R_SYS13, 0x10));
    TRY(wr(b, R_ADC1B, 0x0A));
    TRY(wr(b, R_ADC1C, 0x6A));
    TRY(wr(b, R_GPIO44, 0x58));
    /* From es8311_set_fs: 32-bit I2S slots, MCLK = 256 x rate. */
    uint8_t in, out;
    TRY(rd(b, R_SDPIN, &in));
    TRY(rd(b, R_SDPOUT, &out));
    in = (uint8_t)((in & 0xFC) | 0x10);
    out = (uint8_t)((out & 0xFC) | 0x10);
    TRY(wr(b, R_SDPIN, in));
    TRY(wr(b, R_SDPOUT, out));
    const uint8_t osr = rate <= 16000 ? 0x20 : 0x10;
    TRY(rd(b, R_CLK2, &v));
    TRY(wr(b, R_CLK2, v & 0x07));
    TRY(wr(b, R_CLK5, 0x00));
    TRY(rd(b, R_CLK3, &v));
    TRY(wr(b, R_CLK3, (uint8_t)((v & 0x80) | osr)));
    TRY(rd(b, R_CLK4, &v));
    TRY(wr(b, R_CLK4, (uint8_t)((v & 0x80) | osr)));
    TRY(rd(b, R_CLK7, &v));
    TRY(wr(b, R_CLK7, v & 0xC0));
    TRY(wr(b, R_CLK8, 0xFF));
    TRY(rd(b, R_CLK6, &v));
    TRY(wr(b, R_CLK6, (uint8_t)((v & 0xE0) | 0x03)));      /* BCLK divider 4 - 1 is unused in slave mode, as in the table. */
    /* From es8311_start (both directions). */
    TRY(wr(b, R_RESET, 0x80));
    TRY(wr(b, R_CLK1, 0x3F));
    TRY(rd(b, R_SDPIN, &in));
    TRY(rd(b, R_SDPOUT, &out));
    TRY(wr(b, R_SDPIN, in & 0xBF));
    TRY(wr(b, R_SDPOUT, out & 0xBF));
    TRY(wr(b, R_ADC17, ADC_VOL));
    TRY(wr(b, R_SYS0E, 0x02));
    TRY(wr(b, R_SYS12, 0x00));
    TRY(wr(b, R_SYS14, 0x1A));
    TRY(wr(b, R_SYS0D, 0x01));
    TRY(wr(b, R_ADC15, 0x40));
    TRY(wr(b, R_DAC37, 0x08));
    TRY(wr(b, R_GP45, 0x00));
    TRY(wr(b, R_DAC32, DAC_VOL_0DB));
    return t9_es8311_mute(b, 0);
}

int t9_es8311_mute(const t9_i2c *b, int on) {
    uint8_t v;
    TRY(rd(b, R_DAC31, &v));
    v &= 0x9F;
    return wr(b, R_DAC31, on ? (uint8_t)(v | 0x60) : v);
}

int t9_es8311_close(const t9_i2c *b) {
    TRY(wr(b, R_DAC32, 0x00));
    TRY(wr(b, R_ADC17, 0x00));
    TRY(wr(b, R_SYS0E, 0xFF));
    TRY(wr(b, R_SYS12, 0x02));
    TRY(wr(b, R_SYS14, 0x00));
    TRY(wr(b, R_SYS0D, 0xFA));
    TRY(wr(b, R_ADC15, 0x00));
    TRY(wr(b, R_CLK2, 0x10));
    TRY(wr(b, R_RESET, 0x00));
    TRY(wr(b, R_RESET, 0x1F));
    TRY(wr(b, R_CLK1, 0x30));
    TRY(wr(b, R_CLK1, 0x00));
    TRY(wr(b, R_GP45, 0x00));
    TRY(wr(b, R_SYS0D, 0xFC));
    return wr(b, R_CLK2, 0x00);
}
