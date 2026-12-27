/* lang_pack.h - the console's texts in its nine languages, from the generated blocks of core/lang_data.inc (tools/gen_lang.py makes them from core/lang_<code>.inc, lang_shell*.inc and
 * lang_launch.inc, which stay the tables people edit). English is plain strings. Another language is stored in blocks of at most 1 KB, each unpacked when a text of it is asked for
 * into a cache of four blocks (4 KB, in internal RAM on a board without PSRAM). A pointer to a text of a language other than English stays valid until texts of four other blocks
 * have been asked for: a caller uses the text at once (draws it, copies it, formats with it and up to two more texts). A text whose block does not unpack is the English one. */
#ifndef TC_LANG_PACK_H
#define TC_LANG_PACK_H
/* The receive screen (receive.inc, qr.inc) and its texts are in the receiver image of the device (firmware/t9/main/receive.c), not in its engine image, which defines TC_RECEIVE_SCREEN as 0. */
#ifndef TC_RECEIVE_SCREEN
#define TC_RECEIVE_SCREEN 1
#endif
const char *tc_lang_menu(int lang, int id, int brief);  /* the text of an id of lang.inc (STR_LIST, then STR_LIST_RX), full or brief */
int tc_lang_shell_row(const char *ru);                  /* the row of the launcher's text with that Russian key (lang_shell.inc order), -1 when none */
const char *tc_lang_shell(int lang, int row);           /* its text in lang; Russian: "" (the key is the text) */
const char *tc_lang_reason(int lang, int reason);       /* a REASON_* of lang_launch.inc, a format with its %u */
#endif
