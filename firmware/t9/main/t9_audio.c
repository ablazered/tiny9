/* Audio output task (core 1). Resamples 22050 Hz to the board rate because MAX98357A rejects a 22050 Hz LRCLK. */
#include "audio.h"
#ifndef T9_RECEIVER_IMAGE
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
static SemaphoreHandle_t lock;
static StaticSemaphore_t lock_buf;
void audio_lock(void) { if (lock) xSemaphoreTakeRecursive(lock, portMAX_DELAY); }
void audio_unlock(void) { if (lock) xSemaphoreGiveRecursive(lock); }
#endif
#if T9_HAS_AUDIO
#include <stdlib.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "audio_conv.h"
#include "bu.h"
#include "run.h"
#if T9_AUDIO_ES8311
#include "es8311.h"
#include "i2c_bus.h"
#endif

static const char *TAG = "audio";
enum { RATE = T9_AUDIO_RATE, FRAMES = T9_DMA_FRAMES(T9_AUDIO_RATE), MAX_IN = (FRAMES * TC_SAMPLE_RATE + RATE - 1) / RATE + 2,
       TX_STACK = 6144, TX_PRIO = 6, MIC_STACK = 4096, MIC_PRIO = 5, MIC_RATE = 48000, MIC_OUT = 192, MIC_MAX_IN = MIC_OUT * RATE / MIC_RATE + 3, MIC_RING = 16384, POLL_CHUNK = 960 };

static i2s_chan_handle_t tx, rx;
static TaskHandle_t tx_task_h, mic_task_h;
static volatile uint32_t underruns;
static volatile int amp_pin_on, mic_run;
static t9_audio_stats st;
static uint64_t render_sum;
#ifndef TC_BIG_BSS
#define TC_BIG_BSS
#endif
static int16_t core_pcm[MAX_IN] TC_BIG_BSS, out_pcm[FRAMES] TC_BIG_BSS;
static int32_t tx_frames[2 * FRAMES] TC_BIG_BSS;


static void amp_set(int on) {
#if T9_AUDIO_AMP_GPIO >= 0
    gpio_set_level(T9_AUDIO_AMP_GPIO, on);
#elif T9_AUDIO_AMP_EXPANDER >= 0
    if (bu_expander_out(T9_AUDIO_AMP_EXPANDER, on)) ESP_LOGE(TAG, "the amplifier pin EXIO%d did not answer", T9_AUDIO_AMP_EXPANDER);
#endif
    if (amp_pin_on != on) st.amp_switches++;
    amp_pin_on = on;
}

static bool IRAM_ATTR on_underrun(i2s_chan_handle_t h, i2s_event_data_t *e, void *ctx) { (void)h; (void)e; (void)ctx; underruns++; return false; }

static void tx_task(void *arg) {
    (void)arg;
    t9_resamp rs;
    t9_resamp_init(&rs, TC_SAMPLE_RATE, RATE);
    t9_amp amp = { 0, 0 };
    for (;;) {
        const int n_in = t9_resamp_need(&rs, FRAMES);
        const int64_t t0 = esp_timer_get_time();
        audio_lock();
        const int64_t t1 = esp_timer_get_time();
        tc_audio_render(core_pcm, n_in);
        audio_unlock();
        const int64_t t2 = esp_timer_get_time();
        t9_resamp_run(&rs, core_pcm, out_pcm, FRAMES);
        int loud = 0;
        for (int i = 0; i < FRAMES; i++) { loud |= out_pcm[i]; tx_frames[2 * i] = tx_frames[2 * i + 1] = (int32_t)((uint32_t)(int32_t)out_pcm[i] << 16); }
        if (t1 - t0 > (int64_t)st.lock_max_us) st.lock_max_us = (uint32_t)(t1 - t0);
        render_sum += (uint64_t)(t2 - t1);
        if (t2 - t1 > (int64_t)st.render_max_us) st.render_max_us = (uint32_t)(t2 - t1);
        st.render_hist[(t2 - t1) / 100 < T9_AUDIO_HIST - 1 ? (t2 - t1) / 100 : T9_AUDIO_HIST - 1]++;
        st.render_avg_us = (uint32_t)(render_sum / (st.chunks + 1));
        const int on = t9_amp_step(&amp, loud != 0, FRAMES, RATE);
        if (on != amp_pin_on) {
            amp_set(on);
            if (on) vTaskDelay(1);                     /* The amplifier needs a short delay between enable and the first sound. */
        }
        size_t w;
        i2s_channel_write(tx, tx_frames, sizeof tx_frames, &w, 100);
        st.chunks++;
        st.underruns = underruns;
        st.stack_free = uxTaskGetStackHighWaterMark(NULL);
    }
}

static int16_t *mic_ring;
static volatile uint32_t mic_w, mic_r;

static void mic_task(void *arg) {
    (void)arg;
    static int32_t in_frames[2 * MIC_MAX_IN] TC_BIG_BSS;
    int16_t pick[MIC_MAX_IN], out[MIC_OUT];
    t9_resamp rr;
    t9_resamp_init(&rr, RATE, MIC_RATE);
    while (mic_run) {
        const int n = t9_resamp_need(&rr, MIC_OUT);
        size_t got = 0;
        if (i2s_channel_read(rx, in_frames, (size_t)n * 8, &got, 100) != ESP_OK || got < (size_t)n * 8) continue;
        t9_mic_pick(in_frames, n, T9_AUDIO_MIC_RIGHT, pick);
        t9_resamp_run(&rr, pick, out, MIC_OUT);
        uint32_t w = mic_w;
        if (w - mic_r > MIC_RING - MIC_OUT) { st.mic_overruns += MIC_OUT; continue; }
        for (int i = 0; i < MIC_OUT; i++) mic_ring[(w + (uint32_t)i) & (MIC_RING - 1)] = out[i];
        __atomic_store_n(&mic_w, w + MIC_OUT, __ATOMIC_RELEASE);
    }
    i2s_channel_disable(rx);
    mic_task_h = NULL;
    vTaskDelete(NULL);
}

static void mic_start(void) {
    if (!rx || mic_task_h) return;
    mic_ring = heap_caps_malloc(MIC_RING * sizeof *mic_ring, MALLOC_CAP_8BIT);
    if (!mic_ring) { ESP_LOGE(TAG, "no memory for the microphone ring"); return; }
    mic_w = mic_r = 0;
    mic_run = 1;
    if (i2s_channel_enable(rx) != ESP_OK) { ESP_LOGE(TAG, "the microphone channel did not start"); mic_run = 0; free(mic_ring); mic_ring = NULL; return; }
    if (xTaskCreatePinnedToCore(mic_task, "mic", MIC_STACK, NULL, MIC_PRIO, &mic_task_h, portNUM_PROCESSORS > 1 ? 1 : 0) != pdPASS) { ESP_LOGE(TAG, "no memory for the microphone task"); mic_run = 0; i2s_channel_disable(rx); free(mic_ring); mic_ring = NULL; return; }
    st.mic_on = 1;
}

static void mic_stop(void) {
    if (!mic_task_h) return;
    mic_run = 0;
    while (mic_task_h) vTaskDelay(1);
    free(mic_ring);
    mic_ring = NULL;
    st.mic_on = 0;
}

void t9_audio_poll(void) {
    if (!rx) return;
    const int want = tc_shell_rx_active();
    if (want && !mic_task_h) mic_start();
    else if (!want && mic_task_h) mic_stop();
    while (mic_task_h) {
        const uint32_t w = __atomic_load_n(&mic_w, __ATOMIC_ACQUIRE), have = w - mic_r;
        if (!have) break;
        int16_t buf[POLL_CHUNK];
        const int n = have < POLL_CHUNK ? (int)have : POLL_CHUNK;
        for (int i = 0; i < n; i++) buf[i] = mic_ring[(mic_r + (uint32_t)i) & (MIC_RING - 1)];
        mic_r += (uint32_t)n;
        st.mic_samples += (uint32_t)n;
        tc_chip_count_modem((uint32_t)n);
        if (!tc_shell_rx_push48(buf, n)) { mic_stop(); break; }
    }
}

#if T9_AUDIO_ES8311
static i2c_master_dev_handle_t codec_dev;
static int codec_write(void *ctx, const uint8_t *d, size_t n) { return i2c_master_transmit(ctx, d, n, 20) == ESP_OK ? 0 : -1; }
static int codec_write_read(void *ctx, const uint8_t *w, size_t wn, uint8_t *r, size_t rn) { return i2c_master_transmit_receive(ctx, w, wn, r, rn, 20) == ESP_OK ? 0 : -1; }
static void delay_ms(int ms) { vTaskDelay(pdMS_TO_TICKS(ms) ? pdMS_TO_TICKS(ms) : 1); }

static void codec_start(void) {
    i2c_master_bus_handle_t bus = t9_i2c_bus();
    const i2c_device_config_t dc = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = T9_AUDIO_CODEC_ADDR, .scl_speed_hz = T9_I2C_HZ };
    if (!bus || i2c_master_bus_add_device(bus, &dc, &codec_dev) != ESP_OK) { ESP_LOGE(TAG, "no I2C device for the ES8311: no sound"); return; }
    const t9_i2c c = { codec_dev, codec_write, codec_write_read };
    if (t9_es8311_open(&c, RATE, delay_ms)) { ESP_LOGE(TAG, "the ES8311 at 0x%02x does not answer: no sound", T9_AUDIO_CODEC_ADDR); return; }
    ESP_LOGI(TAG, "ES8311 at 0x%02x, %d Hz, MCLK on GPIO%d", T9_AUDIO_CODEC_ADDR, RATE, T9_AUDIO_MCLK);
}
#endif

void t9_audio_init(void) {
    lock = xSemaphoreCreateRecursiveMutexStatic(&lock_buf);
    memset(&st, 0, sizeof st);
    st.rate = RATE; st.frames = FRAMES; st.desc = T9_DMA_DESC; st.latency_us = (uint32_t)t9_dma_latency_us(RATE);
#if T9_AUDIO_AMP_GPIO >= 0
    const gpio_config_t g = { .pin_bit_mask = 1ULL << T9_AUDIO_AMP_GPIO, .mode = GPIO_MODE_OUTPUT };
    gpio_set_level(T9_AUDIO_AMP_GPIO, 0);
    gpio_config(&g);
#endif
    amp_set(0);
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG((i2s_port_t)T9_AUDIO_I2S, I2S_ROLE_MASTER);
    cc.dma_desc_num = T9_DMA_DESC;
    cc.dma_frame_num = FRAMES;
    cc.auto_clear = true;
    if (i2s_new_channel(&cc, &tx, T9_AUDIO_DIN >= 0 ? &rx : NULL) != ESP_OK) { ESP_LOGE(TAG, "no I2S channel: no sound"); tx = rx = NULL; return; }
    const i2s_std_config_t sc = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = { .mclk = T9_AUDIO_MCLK >= 0 ? T9_AUDIO_MCLK : I2S_GPIO_UNUSED, .bclk = T9_AUDIO_BCLK, .ws = T9_AUDIO_WS, .dout = T9_AUDIO_DOUT,
                      .din = T9_AUDIO_DIN >= 0 ? T9_AUDIO_DIN : I2S_GPIO_UNUSED },
    };
    const i2s_event_callbacks_t cb = { .on_send_q_ovf = on_underrun };
    if (i2s_channel_init_std_mode(tx, &sc) != ESP_OK || i2s_channel_register_event_callback(tx, &cb, NULL) != ESP_OK || (rx && i2s_channel_init_std_mode(rx, &sc) != ESP_OK)) {
        ESP_LOGE(TAG, "I2S init failed: no sound");
        i2s_del_channel(tx); if (rx) i2s_del_channel(rx);
        tx = rx = NULL;
        return;
    }
    ESP_LOGI(TAG, "I2S%d %d Hz, %d buffers of %d frames (%d us), amplifier %s, microphone %s", T9_AUDIO_I2S, RATE, T9_DMA_DESC, FRAMES, t9_dma_latency_us(RATE),
             T9_AUDIO_AMP_GPIO >= 0 ? "GPIO" : T9_AUDIO_AMP_EXPANDER >= 0 ? "expander" : "always on", rx ? "yes" : "no");
}

void t9_audio_run(void) {
    if (!tx || tx_task_h) return;
    if (i2s_channel_enable(tx) != ESP_OK) { ESP_LOGE(TAG, "the output channel did not start: no sound"); return; }   /* The channel is enabled here because an enabled channel needs a DMA buffer every 16 ms. */
#if T9_AUDIO_ES8311
    codec_start();                                    /* The codec setup follows the channel enable because the codec needs MCLK to respond. */
#endif
    if (xTaskCreatePinnedToCore(tx_task, "audio", TX_STACK, NULL, TX_PRIO, &tx_task_h, portNUM_PROCESSORS > 1 ? 1 : 0) != pdPASS) ESP_LOGE(TAG, "no memory for the audio task: no sound");
}

void t9_audio_quiesce(int on) {
    if (on) { audio_lock(); amp_set(0); }
    else audio_unlock();
}

void t9_audio_stats_get(t9_audio_stats *s) { st.underruns = underruns; st.amp_on = (uint32_t)amp_pin_on; *s = st; }
void t9_audio_stats_reset(void) { underruns = 0; st.chunks = st.underruns = st.render_max_us = st.lock_max_us = st.render_avg_us = st.mic_samples = st.mic_overruns = 0; render_sum = 0; memset(st.render_hist, 0, sizeof st.render_hist); }
/* The core uses the DMA queue latency to match music_pos() to the audible sound. */
int tc_host_audio_latency_ms(void) { return (t9_dma_latency_us(RATE) + 500) / 1000; }
int tc_host_can_listen(void) { return T9_AUDIO_DIN >= 0; }
void tc_host_audio_lock(void) { audio_lock(); }        /* The core's lock for the steps of tc_music_module and tc_music_play that the output task reads. */
void tc_host_audio_unlock(void) { audio_unlock(); }
#elif !defined(T9_RECEIVER_IMAGE)
#include "tc.h"
int tc_host_can_listen(void) { return 0; }                      /* No I2S input. This overrides the engine's weak default of 1. */
#endif
