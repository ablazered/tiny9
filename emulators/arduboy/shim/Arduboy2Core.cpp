#include "Arduboy2Core.h"
#include "ab_plat.h"
#include "ab_rt.h"

static bool s_invert, s_all_on;

void Arduboy2Core::idle() { ab_charge_us(1000); }   /* On the device, idle() sleeps until the next 1 ms timer interrupt. */
uint8_t Arduboy2Core::buttonsState() { ab_charge_us(5); return ab_buttons(); }
void Arduboy2Core::invert(bool inverse) { s_invert = inverse; }
void Arduboy2Core::allPixelsOn(bool on) { s_all_on = on; }
bool Arduboy2Core::invertState() { return s_invert; }
bool Arduboy2Core::allOnState() { return s_all_on; }
unsigned long Arduboy2Core::generateRandomSeed() { return ab_random_seed(); }
/* On the device, invert() and allPixelsOn() are display controller modes. The shim applies both modes to the copy for the host. */
static void present(const uint8_t *image) {
  uint8_t *out = ab_screen_begin();
  if (!s_invert && !s_all_on) { memcpy(out, image, WIDTH * HEIGHT / 8); return; }
  for (unsigned i = 0; i < WIDTH * HEIGHT / 8; i++) out[i] = s_all_on ? 0xFF : (uint8_t)~image[i];
}
void Arduboy2Core::paintScreen(const uint8_t *image) { present(image); ab_charge_us(1000); }
void Arduboy2Core::paintScreen(uint8_t image[], bool clear) {
  present(image);
  ab_charge_us(1000);
  if (clear) memset(image, 0, WIDTH * HEIGHT / 8);
}
