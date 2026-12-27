/* Keys by console language. A set is a string of characters in layout order. Every character needs a glyph in all three fonts. */
typedef struct { const char *keys; int cols_cap; } kbd_set;   /* cols_cap: the most keys in a row, 0 = as many as fit */

static const kbd_set SET_LATIN = { "abcdefghijklmnopqrstuvwxyz.,'-?!", 0 };
static const kbd_set SET_SIGNS = { "0123456789+-*/=.,:;!?'\"()[]<>@#$%&_~^|\\{}\xE2\x82\xAC\xC2\xA3", 0 };
static const kbd_set SET_DIGITS = { "0123456789", 5 };
static const kbd_set SET_ES = { "\xC3\xB1\xC3\xA1\xC3\xA9\xC3\xAD\xC3\xB3\xC3\xBA\xC3\xBC\xC2\xBF\xC2\xA1", 0 };
static const kbd_set SET_PT = { "\xC3\xA7\xC3\xA1\xC3\xA0\xC3\xA2\xC3\xA3\xC3\xA9\xC3\xAA\xC3\xAD\xC3\xB3\xC3\xB4\xC3\xB5\xC3\xBA\xC3\xBC", 0 };
static const kbd_set SET_DE = { "\xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F", 0 };
static const kbd_set SET_FR = { "\xC3\xA9\xC3\xA8\xC3\xAA\xC3\xAB\xC3\xA0\xC3\xA2\xC3\xAE\xC3\xAF\xC3\xB4\xC3\xB9\xC3\xBB\xC3\xBC\xC3\xA7\xC5\x93\xC3\xA6\xC3\xBF", 0 };
static const kbd_set SET_RU = { "абвгдеёжзийклмнопрстуфхцчшщъыьэюя.,?!-", 0 };
static const kbd_set SET_UK = { "абвгґдеєжзиіїйклмнопрстуфхцчшщьюя'.,?!-", 0 };
static const kbd_set SET_KANA = { "あいうえおかきくけこさしすせそたちつてとなにぬねのはひふへほまみむめもやゆよらりるれろわをんがぎぐげござじずぜぞだぢづでどばびぶべぼぱぴぷぺぽぁぃぅぇぉっゃゅょゎー、。「」！？", 0 };
static const kbd_set SET_ZH = { "，。、！？：；（）…《》“”", 0 };

enum { KBD_SETS_MAX = 4 };
typedef struct { int n; const kbd_set *sets[KBD_SETS_MAX]; } kbd_layout;
static const kbd_layout KBD_LAYOUTS[TC_LANGS] = {
    [TC_LANG_EN] = { 2, { &SET_LATIN, &SET_SIGNS } },
    [TC_LANG_RU] = { 3, { &SET_RU, &SET_LATIN, &SET_SIGNS } },
    [TC_LANG_UK] = { 3, { &SET_UK, &SET_LATIN, &SET_SIGNS } },
    [TC_LANG_ZH] = { 3, { &SET_LATIN, &SET_ZH, &SET_SIGNS } },
    [TC_LANG_ES] = { 3, { &SET_LATIN, &SET_ES, &SET_SIGNS } },
    [TC_LANG_PT] = { 3, { &SET_LATIN, &SET_PT, &SET_SIGNS } },
    [TC_LANG_DE] = { 3, { &SET_LATIN, &SET_DE, &SET_SIGNS } },
    [TC_LANG_FR] = { 3, { &SET_LATIN, &SET_FR, &SET_SIGNS } },
    [TC_LANG_JA] = { 3, { &SET_KANA, &SET_LATIN, &SET_SIGNS } },
};
static const char *const KBD_LANG_LABEL[TC_LANGS] = { [TC_LANG_EN] = "EN", [TC_LANG_RU] = "RU", [TC_LANG_UK] = "UK", [TC_LANG_ZH] = "ZH", [TC_LANG_ES] = "ES",
                                                      [TC_LANG_PT] = "PT", [TC_LANG_DE] = "DE", [TC_LANG_FR] = "FR", [TC_LANG_JA] = "JA" };
enum { KBD_LANG_KEY = 1 };                                      /* Extra key after the last sign, without a character. The A button on this key selects the next language. Signs page: last in every layout. */
static const kbd_layout KBD_DIGITS_ONLY = { 1, { &SET_DIGITS } };

static uint32_t kbd_upper_of(uint32_t c) {
    if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7)) return c - 32;
    if (c == 0xFF) return 0x178;
    if (c == 0x153) return 0x152;
    if (c >= 0x430 && c <= 0x44F) return c - 32;
    if (c >= 0x450 && c <= 0x45F) return c - 80;
    if (c == 0x491) return 0x490;
    if (c >= 0x3B1 && c <= 0x3C9 && c != 0x3C2) return c - 32;      /* Greek, not the final sigma */
    if (c >= 0x3041 && c <= 0x3096) return c + 0x60;
    return c;
}
