/* lang_pack.inc - the console's texts from the compressed blocks of lang_data.inc (lang_pack.h): a text is read from its block, unpacked into a small cache; English needs none. Included by sys.c,
 * so every build of the core has it. The unpacking is core/inflate.c, which every host links (the cart loader needs it); a build of the drawing code alone (a benchmark, a program's
 * native test) may leave it out and then has the English texts. */
#include "board.h"
#include "cart.h"
#include "lang_pack.h"
#include "lang_data.inc"
__attribute__((weak)) int tc_inflate(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap, tc_inflate_res *res);   /* core/inflate.c, in every host and the tests of the texts */

/* The cache: LP_CACHE blocks unpacked, the one asked for longest ago is the one replaced. 0 in `key` (none) is also the state of a fresh start, so after a hibernation the blocks are
 * simply unpacked again. */
enum { LP_CACHE = 4 };
static TC_BIG_BSS char cache_buf[LP_CACHE][LP_BLOCK];
static TC_BIG_BSS uint32_t cache_key[LP_CACHE], cache_used[LP_CACHE], cache_clock;    /* key: 1 + language, the set (texts or receive screen), the block */

/* text i of the language's set (its blocks), NULL when its block does not unpack (then the caller gives English) */
static const char *packed(const lp_lang *set, int rx, int lang, int i) {
    int b = 0;
    while (b + 1 < set->blocks && set->block[b + 1].first <= i) b++;
    const lp_block *blk = &set->block[b];
    const uint32_t key = (uint32_t)(lang + 1) << 16 | (uint32_t)rx << 15 | (uint32_t)b;
    int slot = -1, old = 0;
    for (int k = 0; k < LP_CACHE && slot < 0; k++) {
        if (cache_key[k] == key) slot = k;
        else if (cache_used[k] < cache_used[old]) old = k;
    }
    if (slot < 0) {
        slot = old;
        cache_key[slot] = 0;
        tc_inflate_res r;
        if (!tc_inflate || tc_inflate(set->z + blk->z_off, blk->z_len, (uint8_t *)cache_buf[slot], blk->raw_len, &r) || r.out_len != blk->raw_len) return NULL;
        cache_key[slot] = key;
    }
    cache_used[slot] = ++cache_clock;
    const char *at = cache_buf[slot], *end = at + blk->raw_len;
    for (int n = i - blk->first; n > 0 && at < end; n--) while (at < end && *at++) {}
    return at < end ? at : NULL;
}

static const char *text(int lang, int i, const char *english) {
    if (lang <= TC_LANG_EN || lang >= TC_LANGS) return english;
    const char *t = packed(&lp_langs[lang], 0, lang, i);
    return t ? t : english;
}

const char *tc_lang_menu(int lang, int id, int brief) {
    const int b = brief ? 1 : 0;
    if (id >= 0 && id < LP_MAIN) return text(lang, id * 2 + b, lp_en_main[id * 2 + b]);
#if TC_RECEIVE_SCREEN
    id -= LP_MAIN;
    if (id >= 0 && id < LP_RX) {
        const char *en = lp_en_rx[id * 2 + b];
        if (lang <= TC_LANG_EN || lang >= TC_LANGS) return en;
        const char *t = packed(&lp_rx_langs[lang], 1, lang, id * 2 + b);
        return t ? t : en;
    }
#endif
    return "";
}

int tc_lang_shell_row(const char *ru) {
    uint32_t h = 0x811C9DC5u;
    for (const uint8_t *p = (const uint8_t *)ru; *p; p++) h = (h ^ *p) * 0x01000193u;
    for (int i = 0; i < LP_SHELL; i++) if (lp_shell_hash[i] == h) return i;
    return -1;
}

const char *tc_lang_shell(int lang, int row) {
    if (row < 0 || row >= LP_SHELL) return "";
    return text(lang, LP_MAIN * 2 + row, lp_en_shell[row]);
}

const char *tc_lang_reason(int lang, int reason) {
    if (reason < 0 || reason >= LP_REASONS) return "";
    return text(lang, LP_MAIN * 2 + LP_SHELL + reason, lp_en_reason[reason]);
}
