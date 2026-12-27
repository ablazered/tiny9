#include <stdio.h>
#include <string.h>
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/idf_additions.h"
#include "bu.h"
#include "t9.h"
#include "audio.h"
#include "hib.h"
#ifdef T9_FIXED_MEM
#include "t9mem.h"
#endif
#ifdef T9_DEBUG_SHELL
#include "debug_shell.h"
#endif

static const char *TAG = "t9";
int tc_host_menu_hint(void) { return 1; }
#ifdef T9_RX_DEBUG
void t9_rx_debug_start(void);
#endif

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

static void stop(const char *why) {
    for (;;) { ESP_LOGE(TAG, "STOPPED: %s", why); vTaskDelay(pdMS_TO_TICKS(5000)); }
}

/* The engine task needs over 16 KB of stack for Game Boy, in PSRAM if present. Flash setup runs in app_main on the internal stack. */
#ifdef T9_FIXED_MEM
enum { ENGINE_STACK = 48 * 1024 };
#else
enum { ENGINE_STACK = CONFIG_ESP_MAIN_TASK_STACK_SIZE };
#endif
/* wasm3 recurses on the C stack (Xtensa has no tail calls) and traps below this floor. The quarter above the stack end is for import calls. */
extern uintptr_t m3_stack_floor;

static int variant;
uint32_t t9_last_now;
static const bu_driver *panel;
static const t9_panel_pins *panel_pins;

enum { BL_STEPS = 6 };
int tc_host_backlight_steps(void) { return panel_pins && panel_pins->bl >= 0 ? BL_STEPS : 0; }
void tc_host_backlight_set(int level) {
    if (!tc_host_backlight_steps()) return;
    level = level < 0 ? 0 : level >= BL_STEPS ? BL_STEPS - 1 : level;
    bu_backlight(panel_pins, panel_pins->bl_min + (100 - panel_pins->bl_min) * level / (BL_STEPS - 1));
}
#ifdef T9_FIXED_MEM
static void show_picture(const uint8_t *px) {
    bu_frame f = { (uint8_t *)(uintptr_t)px, panel_pins->w, panel_pins->h, (panel_pins->w + 7) / 8, tc_color_ink(), tc_color_paper() };
    panel->present(&f);
}
#endif

static void engine_main(void) {
    const tc_board *b = &T9_BOARDS[variant];
    const t9_panel_pins *p = &t9_panels[variant];
    ESP_LOGI(TAG, "board %s, variant %s, panel %s %dx%d, chip %s", T9_BOARD_ID, b->id, p->panel, p->w, p->h, T9_CHIP);
    m3_stack_floor = (uintptr_t)pxTaskGetStackStart(NULL) + ENGINE_STACK / 4;
#ifdef T9_FIXED_MEM
    t9mem_psram("the engine task starts");
#endif
    if (tc_board_set(b)) {
        char why[160];
        const char *r = tc_board_why_not(b);
        snprintf(why, sizeof why, "the engine cannot run this board: %s", r ? r : "no memory block of the size its limits need (pool, cart windows, music, save)");
        stop(why);
    }
#ifndef T9_RECEIVER_IMAGE                          /* The receiver image draws no columns and needs its internal RAM for Wi-Fi. */
    ESP_LOGI(TAG, "column renderers on %s", t9_par_start(b) ? "both cores" : "one core");
#endif
    t9_buttons_init();                 /* Before the panel: some boards reset the panel through the button expander. */
    t9_expander_init();                /* Also before the panel, for boards with a separate expander (TCA9554) and power chip. */
    t9_pmic_init();
#ifdef T9_FIXED_MEM
    t9mem_psram("the board profile and the column worker");
#endif
    t9_audio_init();
    const bu_driver *d = driver_for(p->panel);
    if (d->init(p)) { ESP_LOGE(TAG, "panel init failed: running without a picture"); d = &bu_drv_none; }
    panel = d; panel_pins = p;
    int woke = 0;
#ifdef T9_FIXED_MEM
    t9mem_psram("audio and the panel");
    const int hibernates = !t9_hibernate_init(show_picture);
    t9mem_psram("hibernation");
    if (t9mem_promise(b->heap)) stop("the engine's memory area is smaller than the heap the board promises: lower heap_kb in the board file (boards/tools/board_memory.py)");
    woke = hibernates && t9_try_wake();
    if (woke) show_picture(tc_screen());                  /* The panel may lose its picture during sleep, so the whole restored frame is drawn. */
    else
#endif
#ifdef T9_RECEIVER_IMAGE
    t9_receive_run();
#else
    if (t9_shell_start()) stop("the launcher cartridge does not start");
#endif
#ifdef T9_DEBUG_SHELL
    debug_shell_init();
#endif
#ifdef T9_RX_DEBUG
    t9_rx_debug_start();
#endif
    t9_audio_run();
    ESP_LOGI(TAG, "running");
#ifdef T9_DEBUG_SHELL
    t9_dbg_hold = woke;
#endif
    for (;;) {
#ifdef T9_DEBUG_SHELL
        if (t9_dbg_hold) { debug_shell_poll(); vTaskDelay(1); continue; }
#endif
        const int64_t start = esp_timer_get_time();
        const uint32_t now = (uint32_t)(start / 1000) + t9_clock_offset_ms;
        t9_last_now = now;
        uint32_t buttons = t9_buttons_mask();
#ifdef T9_DEBUG_SHELL
        buttons |= debug_shell_buttons(tc_frame());
#endif
        tc_set_buttons(buttons);
        const int ran = tc_advance(now);
        if (ran > 0) {
            bu_frame f = { (uint8_t *)(uintptr_t)tc_screen(), p->w, p->h, (p->w + 7) / 8, tc_color_ink(), tc_color_paper() };
            d->present(&f);
        }
#ifdef T9_DEBUG_SHELL
        debug_shell_frame(start, ran);
#endif
#ifdef T9_FIXED_MEM
        if (tc_hibernate_requested()) { t9_audio_quiesce(1); t9_hibernate(); t9_audio_quiesce(0); }     /* Audio is paused during the snapshot. t9_hibernate returns only if the board does not sleep. */
#endif
        if (t9_saves_refused()) tc_save_refused();
        t9_audio_poll();
        d->tick(now);
        tc_idle();
#ifdef T9_DEBUG_SHELL
        debug_shell_poll();
#endif
        vTaskDelay(1);
    }
}

#ifdef T9_FIXED_MEM
static void engine_task(void *arg) { (void)arg; engine_main(); }
static void start_engine(void) {
    StackType_t *stack = heap_caps_malloc(ENGINE_STACK, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    StaticTask_t *tcb = heap_caps_malloc(sizeof *tcb, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!stack || !tcb || !xTaskCreateStaticPinnedToCore(engine_task, "engine", ENGINE_STACK / sizeof(StackType_t), NULL, 5, stack, tcb, 0)) stop("no memory for the engine task");
}
#else
static void start_engine(void) { engine_main(); }
#endif

void app_main(void) {
#ifdef T9_RECEIVER_IMAGE
    t9_receive_claim_boot();                                     /* Must be first: after this call, a reset or a power cut boots the normal image. */
#endif
#ifdef T9_FIXED_MEM
    if (t9mem_init()) stop("no PSRAM block for the engine");     /* Must be first: hibernation needs the block at the same address in every boot of this image. */
#endif
    variant = select_variant();
    if (t9_saves_init(T9_BOARDS[variant].save)) ESP_LOGE(TAG, "saves unavailable");
#ifdef T9_FIXED_MEM
    t9mem_psram("the saves");
#endif
    t9_user_mount();
    t9_sd_mount();
    if (t9_carts_init()) stop("no cartridges: write the carts partition with carts.py (launcher=...)");
#ifdef T9_FIXED_MEM
    t9mem_psram("the user volume and the cartridge directory");
#endif
    start_engine();
}
