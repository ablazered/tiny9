#include <string.h>
#include "fx_part.h"
#include "arena.h"

enum { RISE_PX = 14 };
typedef struct { char text[TC_FX_POPUP_TEXT + 1]; int x, y, age, life, scale, font; } popup;
_Static_assert(sizeof(popup) * TC_FX_MAX_POPUPS == TC_POPUPS_BYTES, "arena.h sizes the popups' lease by TC_POPUPS_BYTES");
#ifdef TC_ARENA_HOST      /* Chip without PSRAM: popups exist only after the first popup() of a program takes the memory lease (arena.h). */
#define pop ((popup *)tc_arena_leased(TC_LEASE_POPUPS))
#define have_pop() (pop != NULL)
#else
static popup pop[TC_FX_MAX_POPUPS];
#define have_pop() 1
#endif

void fx_popups_reset(void) { if (have_pop()) memset(pop, 0, TC_POPUPS_BYTES); }
int fx_active_popups(void) { return tc_fx_popup_count() > 0; }

int tc_fx_popup_count(void) {
    int n = 0;
    if (!have_pop()) return 0;
    for (int i = 0; i < TC_FX_MAX_POPUPS; i++) n += pop[i].life > 0;
    return n;
}

int tc_fx_popup(const char *text, int x, int y, int frames, int scale) {
    if (!tc_ondemand(TC_LEASE_POPUPS)) return -1;
    popup *p = &pop[0];
    for (int i = 0; i < TC_FX_MAX_POPUPS; i++) {
        if (!pop[i].life) { p = &pop[i]; break; }
        if (pop[i].age > p->age) p = &pop[i];
    }
    memset(p, 0, sizeof *p);
    strncpy(p->text, text ? text : "", TC_FX_POPUP_TEXT);
    p->x = x;
    p->y = y;
    p->life = frames < 2 ? 2 : frames > 600 ? 600 : frames;
    p->scale = scale < 1 ? 1 : scale > 4 ? 4 : scale;
    p->font = tc.font;
    return 0;
}

void fx_popups_update(void) {
    if (!have_pop()) return;
    for (int i = 0; i < TC_FX_MAX_POPUPS; i++)
        if (pop[i].life && ++pop[i].age >= pop[i].life) pop[i].life = 0;
}

void fx_popups_draw(void) {
    if (!have_pop()) return;
    static const int DX[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, DY[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    for (int i = 0; i < TC_FX_MAX_POPUPS; i++) {
        const popup *p = &pop[i];
        if (!p->life) continue;
        if (p->life - p->age <= p->life / 4 && (p->age & 1)) continue;
        int t = p->age * 256 / p->life, rise = RISE_PX * (256 - (256 - t) * (256 - t) / 256) / 256;
        tc.font = p->font;
        int x = p->x - tc_text_width(p->text) * p->scale / 2, y = p->y - rise;
        tc.color = 0;
        for (int k = 0; k < 8; k++) tc_text_scaled(p->text, x + DX[k] * p->scale, y + DY[k] * p->scale, p->scale, p->scale);
        tc.color = 1;
        tc_text_scaled(p->text, x, y, p->scale, p->scale);
    }
}
