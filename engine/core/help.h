#ifndef TC_HELP_H
#define TC_HELP_H
#include "cart.h"
#include "tc.h"

enum { TC_HELP_HOW = 1, TC_HELP_CONTROLS = 2, TC_HELP_DIFF = 4, TC_HELP_MADE = 8, TC_HELP_HINTS = 16, TC_HELP_SHELF = 32, TC_HELP_SCREEN = 64 };

enum { TC_HELP_ITEM_WORDS = 6 };

typedef struct {
    char how[TC_CART_HOW_MAX + 1], controls[TC_CART_CONTROLS_MAX + 1];
    uint8_t cut;                     /* TC_HELP_* bits of texts shortened (too long) or dropped (invalid difficulty list, too long made-with) */
    char diff[TC_CART_DIFF_MAX + 1];
    char made[TC_CART_MADE_MAX + 1];
    char hints[4];
    char shelf[TC_CART_SHELF_MAX + 1];            /* `-- shelf: DOS`: the shelf name of cart record 0x06 ("" = none, or too long: TC_HELP_SHELF); only the packers use it */
    char want_screen[16];                 /* `-- screen: 400x240` or `-- screen: min 400x240`: the logical screen the program declares (cart record 0x02), as "WxH" or "min WxH" with both 1..65535; "" = none or not valid. Only the packers use it */
} tc_help_text;

/* Header data of the cart that started the running program. All fields are zero or "" without a cart. */
typedef struct {
    char name[TC_CART_NAME_MAX + 1], shelf[TC_CART_SHELF_MAX + 1];
    uint32_t version, size;          /* content version (0 = none), cart file bytes */
    uint16_t min_engine;
    uint8_t type;
} tc_about_info;

/* Stages cart header texts (NULL: none). tc_help_begin, once per start, applies them and fills empty ones from Lua comments (src NULL: WASM). */
void tc_help_stage(const tc_cart_info *ci);
void tc_help_stage_hints(int on);
void tc_help_begin(const char *src, uint32_t len);
void tc_help_scan(const char *src, uint32_t len);   /* Call for each further source file of a multi-file cart. `difficulty(` in a file marks the program as using difficulty(). */
void tc_help_from_header(tc_help_text *t, const tc_cart_info *ci);
void tc_help_from_source(tc_help_text *t, const char *src, uint32_t len);
const tc_help_text *tc_help_running(void);
const tc_about_info *tc_about_running(void);
int tc_help_present(void);                   /* TC_HELP_HOW and TC_HELP_CONTROLS bits of the running program's non-empty texts */

/* Draws the screen for t, scrolled by `scroll` rows. Returns the largest useful scroll, *page = rows visible. Keeps font, color, camera and clip. */
int tc_help_draw(const tc_help_text *t, int scroll, int *page);
/* The same screen with text lines: "KEY\tTEXT" is a row with a key, any other line is a paragraph. */
int tc_text_window(const char *title, const char *text, int scroll);
void tc_help_set_how(const char *text);
#endif
