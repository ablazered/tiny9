#include "driver/gpio.h"
#include "bu.h"

#define X(n, p) { #n, p },
static const struct { const char *name; int pin; } btn[] = { T9_BTN_LIST(X) };
#undef X

const char *bu_button_name(int i) { return btn[i].name; }

void bu_buttons_init(void) {
    for (int i = 0; i < T9_NBUTTONS; i++) {
        const int pin = btn[i].pin;
        gpio_config_t c = { .pin_bit_mask = 1ULL << pin, .mode = GPIO_MODE_INPUT,
            .pull_up_en = (T9_BTN_INTERNAL_PULL(pin) && T9_BTN_ACTIVE_LOW) ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
            .pull_down_en = (T9_BTN_INTERNAL_PULL(pin) && !T9_BTN_ACTIVE_LOW) ? GPIO_PULLDOWN_ENABLE : GPIO_PULLDOWN_DISABLE };
        gpio_config(&c);
    }
}

uint32_t bu_buttons_read(void) {
    uint32_t m = 0;
    for (int i = 0; i < T9_NBUTTONS; i++) m |= (uint32_t)((gpio_get_level(btn[i].pin) == 0) == (T9_BTN_ACTIVE_LOW != 0)) << i;
    return m;
}
