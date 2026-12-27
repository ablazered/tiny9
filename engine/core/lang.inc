/* Short texts in lang_<code>.inc are for widths under 320 px (about 16 cells at 128x64). tools/gen_lang.py makes lang_data.inc from them. */
#include "lang_pack.h"
#define STR_LIST(X) \
    X(S_CONTINUE) X(S_RESTART) X(S_SHELL) X(S_SETTINGS) X(S_HOWTO) X(S_ABOUT) X(S_TURN_OFF) \
    X(S_DIFFICULTY) X(S_VOLUME) X(S_MUSIC) X(S_SFX) X(S_INVERT) X(S_BACKLIGHT) X(S_LANGUAGE) \
    X(S_CHIP) X(S_HINTS) X(S_COLORS) X(S_LOW_BATTERY) X(S_OFF_REFUSED) X(S_SAVE_REFUSED) X(S_SAVE_SPACE) X(S_CHIP_ENFORCE) X(S_MENU) \
    X(S_OFF) X(S_ON) X(S_NEXT_GAME) X(S_NO_HELP) X(S_ABOUT_GAME) X(S_ABOUT_CONSOLE) \
    X(S_MADE_WITH) X(S_VERSION) X(S_SIZE) X(S_PLATFORM) X(S_SHELF) X(S_NEEDS_ENGINE) \
    X(S_TINY9) X(S_PROFILE) X(S_FREE) X(S_UNIT_B) X(S_UNIT_KB) X(S_UNIT_MB) \
    X(S_COLON) X(S_DECIMAL) \
    X(S_BACK) \
    X(S_CH_SOUND) X(S_CH_PICTURE) X(S_CH_NO_PICTURE) \
    X(S_PIC_TONES) X(S_PIC_THRESHOLD) X(S_PIC_BAYER) X(S_PIC_CONTRAST) X(S_PIC_ATKINSON) \
    X(S_KBD_HINT)

#if TC_RECEIVE_SCREEN
#define STR_LIST_RX(X) \
    X(S_RECEIVE) X(S_RX_PASSWORD) X(S_RX_ADDRESS) X(S_RX_STOP) X(S_RX_WAITING) X(S_RX_STARTING) X(S_RX_HOW) X(S_RX_INSTALLED) X(S_RX_REFUSED) X(S_RXR_NAME) X(S_RXR_BIG) X(S_RXR_ROOM) X(S_RXR_NOT_CART) X(S_RXR_NO_PROG) X(S_RXR_TOO_NEW) X(S_RXR_DECLINED) X(S_RXR_FAILED) X(S_RXR_BUSY) X(S_RX_ASK) X(S_RX_ASK_KEYS)
#else
#define STR_LIST_RX(X)
#endif
#define STR_ENUM(id) id,
enum { STR_LIST(STR_ENUM) STR_LIST_RX(STR_ENUM) STR_COUNT };
#ifdef TC_LANG_SOURCE
#define T(id, full, brief) [id] = { full, brief }
#include "lang_en.inc"
#include "lang_ru.inc"
#include "lang_uk.inc"
#include "lang_zh.inc"
#include "lang_es.inc"
#include "lang_pt.inc"
#include "lang_de.inc"
#include "lang_fr.inc"
#include "lang_ja.inc"
static const char *const (*const str_tab[TC_LANGS])[2] = { str_en, str_ru, str_uk, str_zh, str_es, str_pt, str_de, str_fr, str_ja };
#endif

/* BCP 47 code and native language name, in TC_LANG_* order. */
static const struct { const char *code, *name; } langs[TC_LANGS] = {
    { "en", "English" }, { "ru", "Русский" }, { "uk", "Українська" }, { "zh-Hans", "简体中文" }, { "es", "Español" },
    { "pt", "Português" }, { "de", "Deutsch" }, { "fr", "Français" }, { "ja", "日本語" },
};


static int lang;
static const char *tr(int id, int big) { return tc_lang_menu(lang, id, !big); }
