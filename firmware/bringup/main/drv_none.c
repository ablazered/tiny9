/* Stub display driver for boards without a supported panel (e.g. ST7567). Frames are not shown, but serial echo works. */
#include "esp_log.h"
#include "bu.h"

static int init(const t9_panel_pins *p) { ESP_LOGW("bringup", "no driver for panel '%s': frames go nowhere", p->panel); return 0; }
static void present(const bu_frame *f) { (void)f; }
static void tick(uint32_t now_ms) { (void)now_ms; }

const bu_driver bu_drv_none = { "none", init, present, tick };
