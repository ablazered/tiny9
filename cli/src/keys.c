#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "keys.h"
#include "tc.h"

const char *input_help(void) {
    return "Input script: entries separated by newlines or ';'. Each entry is FRAMES BUTTONS.\n"
           "  FRAMES   N (one frame), A-B (inclusive range), A- (from A to the end). Frame 0 is the first update.\n"
           "  BUTTONS  left right up down a b x y start select, joined by '+' (',' or space also work); 'none' = release everything.\n"
           "  '#' starts a comment. Entries that overlap are OR-ed. Frames no entry covers have no buttons held.\n"
           "  Example:  0-30 right; 31 A; 40-60 right+A     (a: Tiny9's A/O button, b: B/X button)\n"
           "System keyboard (kbd_open): while it is open the program gets no update and the frame number stands still, so buttons do nothing and the game's frame\n"
           "  number is the one it was asked in. Answer it with records on that frame number (one frame, not a range), executed in order, one key per tick:\n"
           "    F text:ABC   types the text (UTF-8, to the end of the entry: no ';' or '#'; the keyboard keeps what it takes: digits only for KBD_DIGITS, at most maxlen characters)\n"
           "    F done       finishes the entry (START on the keyboard): kbd() returns the text\n"
           "    F cancel     cancels it: kbd() returns false\n"
           "  Example:  133 text:Ann; 133 done        A keyboard no record answers stays open: the run ends early and the report names the frame (kbd.stuck_frame).\n"
           "  tiny9 check with no script answers every keyboard by itself: types AAA123 (the keyboard keeps what it takes) and Done.\n";
}
static const struct { const char *name; uint32_t bit; } BTN[] = {
    {"left", TC_BTN_LEFT}, {"right", TC_BTN_RIGHT}, {"up", TC_BTN_UP}, {"down", TC_BTN_DOWN}, {"a", TC_BTN_A}, {"b", TC_BTN_B},
    {"x", TC_BTN_X}, {"y", TC_BTN_Y}, {"start", TC_BTN_START}, {"select", TC_BTN_SELECT}, {"menu", TC_BTN_MENU}, {"none", 0}};   /* The device's debug shell presses menu. tiny9 runs keep only the game buttons. */

int input_buttons(const char *s, uint32_t *m, char *err, size_t errn) {
    *m = 0;
    while (*s) {
        while (*s && (isspace((unsigned char)*s) || *s == '+' || *s == ',')) s++;
        if (!*s) break;
        char w[16]; size_t k = 0;
        while (*s && !isspace((unsigned char)*s) && *s != '+' && *s != ',' && k < sizeof w - 1) w[k++] = (char)tolower((unsigned char)*s++);
        w[k] = 0;
        int ok = 0;
        for (size_t i = 0; i < sizeof BTN / sizeof *BTN; i++) if (!strcmp(w, BTN[i].name)) { *m |= BTN[i].bit; ok = 1; }
        if (!ok) { snprintf(err, errn, "unknown button '%s' (use left right up down a b x y start select menu)", w); return -1; }
    }
    return 0;
}
static int kbd_record(const char *s, long frame, KbdScript *k, char *err, size_t errn) {   /* s starts after the frame number. Returns 0 for a parsed keyboard record, -1 for another kind of record and -2 for a bad record. */
    while (isspace((unsigned char)*s)) s++;
    char w[7] = {0};
    for (int i = 0; i < 6 && s[i]; i++) w[i] = (char)tolower((unsigned char)s[i]);
    int kind = !strncmp(w, "text:", 5) ? KBD_REC_TEXT : !strncmp(w, "done", 4) ? KBD_REC_DONE : !strncmp(w, "cancel", 6) ? KBD_REC_CANCEL : -1;
    if (kind < 0) return -1;
    if (!k) { snprintf(err, errn, "the system keyboard records (text:, done, cancel) are for `tiny9 run` and `tiny9 check`"); return -2; }
    if (k->n == KBD_REC_MAX) { snprintf(err, errn, "more than %d system keyboard records", KBD_REC_MAX); return -2; }
    KbdRec *r = &k->rec[k->n++];
    r->frame = (int)frame; r->kind = kind; r->text[0] = 0;
    if (kind == KBD_REC_TEXT) {
        size_t n = strlen(s + 5);
        while (n && isspace((unsigned char)s[5 + n - 1])) n--;
        if (n >= sizeof r->text) { snprintf(err, errn, "text: is longer than %d bytes", KBD_REC_TEXT_MAX - 1); return -2; }
        memcpy(r->text, s + 5, n); r->text[n] = 0;
    }
    return 0;
}
int input_parse_kbd(const char *text, uint32_t *masks, int frames, KbdScript *kbd, char *err, size_t errn) {
    char *t = strdup(text), *save = NULL;
    int lineno = 0, rc = 0;
    for (char *e = t; *e; e++) if (*e == ';' || *e == '\r') *e = '\n';
    for (char *ln = strtok_r(t, "\n", &save); ln; ln = strtok_r(NULL, "\n", &save)) {
        lineno++;
        char *h = strchr(ln, '#'); if (h) *h = 0;
        while (isspace((unsigned char)*ln)) ln++;
        if (!*ln) continue;
        char *end; long a = strtol(ln, &end, 10), b = a;
        if (end == ln) { snprintf(err, errn, "entry %d '%s': expected a frame number first", lineno, ln); rc = -1; break; }
        if (*end == '-') { end++; b = isdigit((unsigned char)*end) ? strtol(end, &end, 10) : frames - 1; }
        if (a < 0 || b < a) { snprintf(err, errn, "entry %d '%s': bad frame range", lineno, ln); rc = -1; break; }
        int kr = kbd_record(end, a, kbd, err, errn);
        if (kr == -2) { rc = -1; break; }
        if (kr == 0) {
            if (b != a) { snprintf(err, errn, "entry %d '%s': a system keyboard record takes one frame number, not a range", lineno, ln); rc = -1; break; }
            continue;
        }
        uint32_t m;
        if (input_buttons(end, &m, err, errn)) { rc = -1; break; }
        for (long f = a; f <= b && f < frames; f++) masks[f] |= m | (uint32_t)COVERED;
    }
    free(t);
    return rc;
}
int input_parse(const char *text, uint32_t *masks, int frames, char *err, size_t errn) { return input_parse_kbd(text, masks, frames, NULL, err, errn); }
