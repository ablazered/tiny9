#include "t9.h"
#ifdef T9_POWER_BATTERY_ADC
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"

#ifndef T9_POWER_DIVIDER
#define T9_POWER_DIVIDER 1.0
#endif
#ifndef T9_POWER_ATTEN_DB
#define T9_POWER_ATTEN_DB 12
#endif
enum { SAMPLES = 8 };

static adc_atten_t attenuation(void) {
    const double db = T9_POWER_ATTEN_DB;
    return db < 1 ? ADC_ATTEN_DB_0 : db < 4 ? ADC_ATTEN_DB_2_5 : db < 9 ? ADC_ATTEN_DB_6 : ADC_ATTEN_DB_12;
}

static adc_oneshot_unit_handle_t unit;
static adc_cali_handle_t cali;
static adc_channel_t channel;
static int state;                                   /* 0: not tried, 1: ready, -1: the pin is not an ADC pin or the ADC failed to start */

static int start(void) {
    adc_unit_t u;
    if (adc_oneshot_io_to_channel(T9_POWER_BATTERY_ADC, &u, &channel) != ESP_OK) return -1;
    adc_oneshot_unit_init_cfg_t uc = { .unit_id = u, .ulp_mode = ADC_ULP_MODE_DISABLE };
    if (adc_oneshot_new_unit(&uc, &unit) != ESP_OK) return -1;
    adc_oneshot_chan_cfg_t cc = { .atten = attenuation(), .bitwidth = ADC_BITWIDTH_DEFAULT };
    if (adc_oneshot_config_channel(unit, channel, &cc) != ESP_OK) return -1;
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    adc_cali_curve_fitting_config_t cf = { .unit_id = u, .chan = channel, .atten = cc.atten, .bitwidth = cc.bitwidth };
    if (adc_cali_create_scheme_curve_fitting(&cf, &cali) != ESP_OK) return -1;
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    adc_cali_line_fitting_config_t lf = { .unit_id = u, .atten = cc.atten, .bitwidth = cc.bitwidth };
    if (adc_cali_create_scheme_line_fitting(&lf, &cali) != ESP_OK) return -1;
#else
    return -1;
#endif
    return 1;
}

int tc_host_battery_mv(void) {
    if (!state) state = start();
    if (state < 0) return -1;
    int sum = 0;
    for (int i = 0; i < SAMPLES; i++) {
        int raw;
        if (adc_oneshot_read(unit, channel, &raw) != ESP_OK) return -1;
        sum += raw;
    }
    int mv;
    if (adc_cali_raw_to_voltage(cali, sum / SAMPLES, &mv) != ESP_OK) return -1;
    return (int)(mv * (double)T9_POWER_DIVIDER + 0.5);
}
#endif
