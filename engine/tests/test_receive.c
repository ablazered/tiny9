#include "boards.h"
#include <stdio.h>
#include "run_host.h"
#include "tc_state.h"
#include "board.h"


static void test_qr(void) {
    static const char *const T[] = { "A", "12345678901234", "123456789012345", "WIFI:T:WPA;S:T9-AB12;P:abcdefgh;;", "WIFI:T:WPA;S:T9-AB12;P:abcdefgh;;12345678", "WIFI:T:WPA;S:T9-AB12;P:abcdefgh;;1234567890" };
    static const int SIDE[] = { 21, 21, 25, 29, 29, 0 };
    static uint8_t m[29 * 29];
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) {
        const int side = tc_qr_encode(T[i], m, sizeof m);
        CHECK_EQ(side, SIDE[i]);
        if (!side) continue;
        char path[64];
        snprintf(path, sizeof path, "build/receive/qr-%u.txt", i);
        FILE *f = fopen(path, "w");
        if (!f) { CHECK(0); continue; }
        fprintf(f, "%s\n", T[i]);
        for (int y = 0; y < side; y++) { for (int x = 0; x < side; x++) fputc(m[y * side + x] ? '1' : '0', f); fputc('\n', f); }
        fclose(f);
    }
    CHECK_EQ(tc_qr_encode("A", m, 400), 0);
}

static void test_texts(void) {
    for (int l = 0; l < TC_LANGS; l++) {
        for (int r = TC_RXR_NAME; r < TC_RXR_COUNT; r++) CHECK(tc_receive_reason(r, l)[0] != 0);
        if (l) for (int r = TC_RXR_NAME; r < TC_RXR_COUNT; r++) CHECK(strcmp(tc_receive_reason(r, l), tc_receive_reason(r, TC_LANG_EN)) != 0 || r == TC_RXR_ROOM);
    }
    CHECK(tc_receive_reason(0, 0)[0] == 0 && tc_receive_reason(TC_RXR_COUNT, 0)[0] == 0 && tc_receive_reason(1, TC_LANGS)[0] == 0);
}

static void p_draw(void) { tc_cls(0); }
static const tc_program prog = { NULL, NULL, p_draw };

static void save_frame(const char *name) {
    char path[160];
    snprintf(path, sizeof path, "build/receive/%s-%dx%d.bin", name, tc_phys_w(), tc_phys_h());
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(tc_screen(), 1, (size_t)tc_phys_bytes(), f); fclose(f); }
}

static void shot(const tc_rx_view *v, const char *name) {
    tc_cls(0);
    tc_receive_draw(v);
    tc_present((uint8_t *)tc_screen());
    save_frame(name);
}

static void test_screens(void) {
    static const tc_rx_file files[] = {
        { "tetris.gb", 262144, 262144, TC_RX_FILE_DONE, 0 },
        { "game with a very long name that does not fit.t9", 100000, 400000, TC_RX_FILE_ACTIVE, 0 },
        { "notes.txt", 12, 12, TC_RX_FILE_REFUSED, TC_RXR_NO_PROG },
        { "big.gb", 0, 9000000, TC_RX_FILE_REFUSED, TC_RXR_BIG },
        { "ai.t9", 40000, 40000, TC_RX_FILE_ACTIVE, 0 },
    };
    const tc_board *st7305 = tc_catalog_find("esp32s3-st7305-384x168");
    CHECK(st7305 != NULL);
    for (int b = 0; b < TB_COUNT + 1; b++) {
        if (b < TB_COUNT) CHECK_EQ(tb_use(b), 0);
        else if (st7305) { CHECK_EQ(tc_board_set(st7305), 0); tc_set_screen(tc_phys_w(), tc_phys_h()); }
        else continue;
        tc_run(&prog);
        long ink[4];
        for (int l = 0; l < TC_LANGS; l++) {
            tc_set_lang(l);
            const tc_rx_view starting = { NULL, NULL, NULL, NULL, 0, -1 };
            const tc_rx_view waiting = { "T9-AB12", "k7mxq4hn", "http://192.168.4.1", NULL, 0, -1 };
            const tc_rx_view busy = { "T9-AB12", "k7mxq4hn", "http://192.168.4.1", files, 5, -1 };
            const tc_rx_view ask = { "T9-AB12", "k7mxq4hn", "http://192.168.4.1", files + 4, 1, 0 };
            const tc_rx_view *views[4] = { &starting, &waiting, &busy, &ask };
            static const char *const names[4] = { "starting", "waiting", "files", "ask" };
            for (int k = 0; k < 4; k++) {
                char name[48];
                tc_cls(0);
                tc_receive_draw(views[k]);
                ink[k] = count_ink();
                CHECK(ink[k] > 0);
                snprintf(name, sizeof name, "%s-%s", names[k], tc_lang_code(l));
                shot(views[k], name);
            }
            CHECK(ink[1] != ink[2] && ink[0] != ink[1]);
        }
        tc_set_lang(TC_LANG_EN);
    }
    CHECK_EQ(tb_use(TB_LS027B7DH01), 0);
}

void test_receive(void) {
    test_qr();
    test_texts();
    test_screens();
}
