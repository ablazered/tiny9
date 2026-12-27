/* Test oracle for the Lua port: runs the Rogue 5.4.4 sources with a stub curses and dumps the game state for comparison. */
#include <curses.h>
#include "rogue.h"
int wizard = 0;
void quit(int s) { exit(3); }
void death(char m) { printf("DEATH %c seed %d\n", m, seed); exit(4); }
int md_hasclreol(void) { return 1; }
int md_getuid(void) { return 0; }
void md_raw_standout(void) {} void md_raw_standend(void) {}
void save_game(void) {} 
void total_winner(void) { exit(5); }
void flush_type(void) {}
static char keys[8192]; static int nk, kpos;
static int tog, play_mode; static void finish_play(void);
int md_readchar(void) { if (kpos >= nk && play_mode) finish_play(); return kpos < nk ? (unsigned char)keys[kpos++] : ((tog++ & 1) ? 27 : ' '); }
int md_getpid(void) { return 1; }
void md_sleep(int s) {}
void score(int a, int f, char m) {}
char *unctrl_s(int c) { return "?"; }
int add_line_stub;
static void dump_thing(const char *tag, THING *t) {
    if (t->o_type == 0) return;
}
static void dump(int lvl) {
    printf("LEVEL %d hero %d,%d stairs %d,%d ntraps %d purse %d no_food %d seed %d\n", lvl, hero.y, hero.x, stairs.y, stairs.x, ntraps, purse, no_food, seed);
    for (int y = 0; y < NUMLINES; y++) { for (int x = 0; x < NUMCOLS; x++) { char c = chat(y, x); putchar(c ? c : '?'); } putchar('\n'); }
    for (int y = 0; y < NUMLINES; y++) { for (int x = 0; x < NUMCOLS; x++) printf("%02x", (unsigned char)flat(y, x)); putchar('\n'); }
    for (int i = 0; i < MAXROOMS; i++) {
        struct room *r = &rooms[i];
        printf("ROOM %d pos %d,%d max %d,%d gold %d,%d val %d flags %d nexits %d:", i, r->r_pos.y, r->r_pos.x, r->r_max.y, r->r_max.x, r->r_gold.y, r->r_gold.x, r->r_goldval, r->r_flags, r->r_nexits);
        for (int k = 0; k < r->r_nexits; k++) printf(" %d,%d", r->r_exit[k].y, r->r_exit[k].x);
        printf("\n");
    }
    for (int i = 0; i < MAXPASS; i++) {
        struct room *r = &passages[i];
        printf("PASS %d nexits %d:", i, r->r_nexits);
        for (int k = 0; k < r->r_nexits; k++) printf(" %d,%d", r->r_exit[k].y, r->r_exit[k].x);
        printf("\n");
    }
    for (THING *o = lvl_obj; o; o = next(o))
        printf("OBJ type %d which %d pos %d,%d count %d hplus %d dplus %d arm %d flags %d group %d dmg %s hurl %s launch %d\n", o->o_type, o->o_which, o->o_pos.y, o->o_pos.x,
               o->o_count, o->o_hplus, o->o_dplus, o->o_arm, o->o_flags, o->o_group, o->o_damage, o->o_hurldmg, o->o_launch);
    for (THING *m = mlist; m; m = next(m)) {
        printf("MON %c pos %d,%d hp %d/%d lvl %d arm %d exp %d str %d flags %d dmg %s room %d dest %d,%d pack", m->t_type, m->t_pos.y, m->t_pos.x, m->t_stats.s_hpt, m->t_stats.s_maxhp,
               m->t_stats.s_lvl, m->t_stats.s_arm, m->t_stats.s_exp, m->t_stats.s_str, m->t_flags, m->t_stats.s_dmg, (m->t_room >= rooms && m->t_room < rooms + MAXROOMS) ? (int)(m->t_room - rooms) : 100 + (int)(m->t_room - passages), m->t_dest ? m->t_dest->y : -1, m->t_dest ? m->t_dest->x : -1);
        for (THING *p = m->t_pack; p; p = next(p)) printf(" [%d %d %d]", p->o_type, p->o_which, p->o_count);
        printf("\n");
    }
    printf("RNG %d\n", seed);
}
static unsigned fnv_buf(const unsigned char *p, int n) { unsigned h = 2166136261u; for (int i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u; return h; }
static void setup_game(int s) {
    memset(stdscr->ch, ' ', sizeof stdscr->ch);
    dnum = seed = s;
    hw = newwin(24, 80, 0, 0);
    init_probs(); init_player(); init_names(); init_colors(); init_stones(); init_materials();
    level = 1; new_level();
    start_daemon(runners, 0, AFTER); start_daemon(doctor, 0, AFTER); fuse(swander, 0, spread(70), AFTER); start_daemon(stomach, 0, AFTER);
    oldpos = hero; oldrp = roomin(&hero);
}
static THING *mk_item(int type, int which) {
    THING *o = new_item();
    o->o_type = type; o->o_which = which; o->o_hplus = 0; o->o_dplus = 0; strcpy(o->o_damage, "0x0"); strcpy(o->o_hurldmg, "0x0");
    o->o_arm = 11; o->o_count = 1; o->o_group = 0; o->o_flags = 0;
    return o;
}
static void state(void) {
    printf("STATE hp %d/%d str %d/%d lvl %d exp %d arm %d flags %d food %d hunger %d nocmd %d nomove %d purse %d dlevel %d seed %d huh [%s]\n",
           pstats.s_hpt, max_hp, pstats.s_str, max_stats.s_str, pstats.s_lvl, pstats.s_exp, pstats.s_arm, player.t_flags, food_left, hungry_state, no_command, no_move, purse, level, seed, huh);
    for (THING *o = pack; o; o = next(o)) printf("PK %c %d %d %d f%d h%d d%d a%d g%d\n", o->o_packch, o->o_type, o->o_which, o->o_count, o->o_flags, o->o_hplus, o->o_dplus, o->o_arm, o->o_group);
    printf("KNOW");
    for (int i = 0; i < MAXPOTIONS; i++) printf("%d", pot_info[i].oi_know); printf(" ");
    for (int i = 0; i < MAXSCROLLS; i++) printf("%d", scr_info[i].oi_know); printf(" ");
    for (int i = 0; i < MAXRINGS; i++) printf("%d", ring_info[i].oi_know); printf(" ");
    for (int i = 0; i < MAXSTICKS; i++) printf("%d", ws_info[i].oi_know); printf("\n");
    for (THING *m = mlist; m; m = next(m)) printf("M %c %d,%d hp %d flags %d room %d dest %d,%d\n", m->t_type, m->t_pos.y, m->t_pos.x, m->t_stats.s_hpt, m->t_flags, (m->t_room >= rooms && m->t_room < rooms + MAXROOMS) ? (int)(m->t_room - rooms) : 100 + (int)(m->t_room - passages), m->t_dest ? m->t_dest->y : -1, m->t_dest ? m->t_dest->x : -1);
    unsigned char pc[2560], pf[2560]; for (int i = 0; i < 2560; i++) { pc[i] = places[i].p_ch; pf[i] = places[i].p_flags; }
    printf("MAP %d %d hero %d,%d room %d\n", (int)fnv_buf(pc, 2560), (int)fnv_buf(pf, 2560), hero.y, hero.x, (player.t_room >= rooms && player.t_room < rooms + MAXROOMS) ? (int)(player.t_room - rooms) : 100 + (int)(player.t_room - passages));
}
static void item_case(int s, int type, int which, const char *k) {
    setup_game(s);
    nk = strlen(k); memcpy(keys, k, nk); kpos = 0;
    THING *o = mk_item(type, which);
    if (type == RING) { if (which == R_ADDSTR || which == R_PROTECT || which == R_ADDHIT || which == R_ADDDAM) o->o_arm = 2; else if (which == R_AGGR || which == R_TELEPORT) o->o_flags |= ISCURSED; }
    if (type == STICK) fix_stick(o);
    add_pack(o, TRUE);
    for (int q = 0; q < MAXPOTIONS; q++) pot_info[q].oi_guess = strdup("g");
    for (int q = 0; q < MAXSCROLLS; q++) scr_info[q].oi_guess = strdup("g");
    for (int q = 0; q < MAXRINGS; q++) ring_info[q].oi_guess = strdup("g");
    for (int q = 0; q < MAXSTICKS; q++) ws_info[q].oi_guess = strdup("g");
    THING *g = mk_item(POTION, (type == POTION && which == 11) ? 10 : 11); add_pack(g, TRUE);
    THING *h = mk_item(SCROLL, (type == SCROLL && which == S_SLEEP) ? S_SCARE : S_SLEEP); add_pack(h, TRUE);
    THING *i = mk_item(RING, R_ADDSTR); i->o_arm = 1; add_pack(i, TRUE);
    THING *j = mk_item(STICK, WS_NOP); j->o_arm = 3; strcpy(j->o_damage, "1x1"); add_pack(j, TRUE);
    for (int r = 0; r < MAXROOMS; r++) {
        struct room *rp = &rooms[r];
        if (!(rp->r_flags & ISGONE) && !(rp->r_flags & ISMAZE) && rp->r_max.x >= 8 && rp->r_max.y >= 4) {
            hero.y = rp->r_pos.y + 1; hero.x = rp->r_pos.x + 1; proom = roomin(&hero);
            THING *m = new_item(); coord c = { rp->r_pos.x + 4, rp->r_pos.y + 1 };
            if (moat(c.y, c.x) == NULL) new_monster(m, 'K', &c);
            break;
        }
    }
    delta.y = 0; delta.x = 1;
    if (type == POTION) quaff(); else if (type == SCROLL) read_scroll(); else if (type == RING) ring_on();
    else if (type == STICK) { if (get_dir()) do_zap(); }
    waste_time(); waste_time(); waste_time();
    state();
}
static int place_hero(void) {
    for (int r = 0; r < MAXROOMS; r++) {
        struct room *rp = &rooms[r];
        if (!(rp->r_flags & ISGONE) && !(rp->r_flags & ISMAZE) && rp->r_max.x >= 8 && rp->r_max.y >= 4) {
            hero.y = rp->r_pos.y + 1; hero.x = rp->r_pos.x + 1; proom = roomin(&hero); return 1;
        }
    }
    return 0;
}
static void mon_case(int s, int type, int lvl, int rounds) {
    setup_game(s);
    nk = 0; kpos = 0;
    level = lvl;
    purse = 100;
    for (int q = 0; q < MAXPOTIONS; q++) pot_info[q].oi_guess = strdup("g");
    THING *g = mk_item(POTION, 11); add_pack(g, TRUE);
    THING *h = mk_item(SCROLL, S_SLEEP); add_pack(h, TRUE);
    if (!place_hero()) { printf("NOROOM\n"); return; }
    pstats.s_hpt = 900; player.t_stats.s_maxhp = 900;
    coord c = { hero.x + 1, hero.y };
    THING *m = new_item(); new_monster(m, type, &c);
    for (int r = 0; r < rounds; r++) { do_move(0, 1); runners(); }
    state();
}
static int play_cmds;
static void finish_play(void) {
    printf("COMMANDS %d keys %d\n", play_cmds, kpos);
    state();
    for (int y = 0; y < 24; y++) { for (int x = 0; x < 80; x++) putchar(stdscr->ch[y * 80 + x] ? stdscr->ch[y * 80 + x] : '?'); putchar('\n'); }
    exit(0);
}
static void play_case(int s, const char *k) {
    setup_game(s);
    nk = strlen(k); memcpy(keys, k, nk); kpos = 0; tog = 0; play_mode = 1;
    for (play_cmds = 0; play_cmds < 100000; play_cmds++) {
        command();
        if ((play_cmds + 1) % 50 == 0) { printf("T %d keys %d seed %d hero %d,%d hp %d\n", play_cmds + 1, kpos, seed, hero.y, hero.x, pstats.s_hpt); }
    }
}
int main(int argc, char **argv) {
    if (strcmp(argv[1], "play") == 0) { play_case(atoi(argv[2]), argv[3]); return 0; }
    if (strcmp(argv[1], "mon") == 0) { mon_case(atoi(argv[2]), argv[3][0], atoi(argv[4]), atoi(argv[5])); return 0; }
    if (strcmp(argv[1], "item") == 0) { item_case(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), argc > 5 ? argv[5] : ""); return 0; }
    int s = atoi(argv[1]), nlev = atoi(argv[2]);
    memset(stdscr->ch, ' ', sizeof stdscr->ch);
    dnum = seed = s;
    hw = newwin(24, 80, 0, 0);
    init_probs(); init_player(); init_names(); init_colors(); init_stones(); init_materials();
    printf("SEED %d\n", s);
    printf("NAMES");
    for (int i = 0; i < MAXPOTIONS; i++) printf(" %s", p_colors[i]);
    for (int i = 0; i < MAXSCROLLS; i++) printf(" |%s", s_names[i]);
    for (int i = 0; i < MAXRINGS; i++) printf(" %s", r_stones[i]);
    for (int i = 0; i < MAXSTICKS; i++) printf(" %s:%s", ws_type[i], ws_made[i]);
    printf("\n");
    printf("PACK"); for (THING *o = pack; o; o = next(o)) printf(" [%c %d %d %d]", o->o_packch, o->o_type, o->o_which, o->o_count); printf("\n");
    for (int l = 1; l <= nlev; l++) { level = l; new_level(); dump(l); }
    return 0;
}
int rnd(int range) { return range == 0 ? 0 : abs((int) RN) % range; }
int roll(int number, int sides) { int d = 0; while (number--) d += rnd(sides) + 1; return d; }
void shell(void) {}
