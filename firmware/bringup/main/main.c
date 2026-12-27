/* Test firmware for panel bring-up, not the engine. */
#include <stdio.h>
#include <string.h>
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "bu.h"

static const char *TAG = "bringup";

static int select_variant(void) {
#ifdef T9_PANEL_SELECT_GPIO
    gpio_config_t g = { .pin_bit_mask = 1ULL << T9_PANEL_SELECT_GPIO, .mode = GPIO_MODE_INPUT, .pull_up_en = T9_PANEL_SELECT_PULL_UP ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE };
    gpio_config(&g);
    vTaskDelay(pdMS_TO_TICKS(5));
    return gpio_get_level(T9_PANEL_SELECT_GPIO) ? T9_PANEL_SELECT_HIGH : T9_PANEL_SELECT_LOW;
#else
    return 0;
#endif
}

static const bu_driver *driver_for(const char *panel) {
    const bu_driver *all[] = { &bu_drv_ls027b7dh01, &bu_drv_oled, &bu_drv_st7305_42, &bu_drv_st7305_29, &bu_drv_axs15231b };
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) if (!strcmp(all[i]->panel, panel)) return all[i];
    return &bu_drv_none;
}

void app_main(void) {
    const t9_panel_pins *p = &t9_panels[select_variant()];
    ESP_LOGI(TAG, "board %s (%s), variant %s, panel %s %dx%d", T9_BOARD_ID, T9_BOARD_STATUS, p->variant, p->panel, p->w, p->h);
    const bu_driver *d = driver_for(p->panel);
    bu_frame f;
    if (bu_frame_init(&f, p->w, p->h) || d->init(p)) { ESP_LOGE(TAG, "panel init failed: continuing with the serial echo only"); d = &bu_drv_none; }
    bu_buttons_init();
    bu_pattern(&f);
    bu_beep();
    uint32_t last = 0;
    for (int frame = 0;; frame++) {
        uint32_t m = bu_buttons_read();
        if (m != last) {
            char names[96] = "";
            for (int i = 0; i < T9_NBUTTONS; i++) if (m & (1u << i)) { strncat(names, bu_button_name(i), sizeof names - strlen(names) - 2); strcat(names, " "); }
            printf("BTN 0x%03x %s\n", (unsigned)m, names);
            last = m;
        }
        bu_buttons_draw(&f, m);
        d->present(&f);
        d->tick((uint32_t)(esp_timer_get_time() / 1000));
        vTaskDelay(pdMS_TO_TICKS(33));
    }
}
