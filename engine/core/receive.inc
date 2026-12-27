/* Screen for receiving files over Wi-Fi (tc.h). The host runs the network and calls tc_receive_draw when the host draws a frame. */

static const uint8_t rx_reason_text[TC_RXR_COUNT] = { 0, S_RXR_NAME, S_RXR_BIG, S_RXR_ROOM, S_RXR_NOT_CART, S_RXR_NO_PROG, S_RXR_TOO_NEW, S_RXR_DECLINED, S_RXR_FAILED, S_RXR_BUSY };

const char *tc_receive_reason(int reason, int lang_id) {
    if (reason <= 0 || reason >= TC_RXR_COUNT || lang_id < 0 || lang_id >= TC_LANGS) return "";
    return tc_lang_menu(lang_id, rx_reason_text[reason], 0);
}

static int rx_cmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (uint8_t)*a - (uint8_t)*b; }
static int rx_prefix(const char *s, const char *p) { while (*p && *s == *p) { s++; p++; } return *p != 0; }      /* 0 when s starts with p */

static int rx_wrap(const char *s, int x, int y, int w, int draw) {
    const int maxc = w / tc_font_w() > 0 ? w / tc_font_w() : 1, rh = tc_font_h();
    int lines = 0;
    for (const char *p = s; *p; lines++) {
        const char *q = p, *space = NULL, *end, *next;
        int cells = 0;
        for (;;) {
            const char *r = q;
            const uint32_t cp = tc_utf8_next(&r);
            if (!cp) { end = next = q; break; }
            const int c = tc_cells(cp);
            if (cells + c > maxc) { if (space) { end = space; next = space + 1; } else { end = next = q; } break; }
            if (cp == ' ') space = q;
            cells += c;
            q = r;
        }
        if (next == p) { const char *r = p; tc_utf8_next(&r); end = next = r; }
        if (draw) {
            char buf[160];
            int n = (int)(end - p) < (int)sizeof buf - 1 ? (int)(end - p) : tc_utf8_cut(p, (int)sizeof buf - 1);
            for (int i = 0; i < n; i++) buf[i] = p[i];
            buf[n] = 0;
            tc_text(buf, x, y + lines * rh);
        }
        p = next;
    }
    return lines;
}

static void rx_text(const char *s, int x, int y, int w) {
    char buf[96];
    tc_text_fit(s, w, buf, sizeof buf);
    tc_text(buf, x, y);
}

static void rx_files(const tc_rx_view *v, int x0, int y0, int rows, int w, int big, int roomy, int rh) {
    int from = v->nfiles, used = 0;
    while (from > 0) {
        const int need = v->files[from - 1].state == TC_RX_FILE_REFUSED && roomy ? 2 : 1;
        if (used + need > rows) break;
        used += need;
        from--;
    }
    for (int i = from, y = y0; i < v->nfiles; i++) {
        const tc_rx_file *f = &v->files[i];
        char st[48];
        sbuf b = { st, 0, sizeof st };
        st[0] = 0;
        if (f->state == TC_RX_FILE_ACTIVE) {
            sb_num(&b, f->total ? (uint32_t)((uint64_t)f->done * 100 / f->total) : 0);
            sb_str(&b, "%");
            if (roomy) { sb_str(&b, " "); sb_num(&b, (f->done + 1023) / 1024); sb_str(&b, "/"); sb_num(&b, (f->total + 1023) / 1024); sb_str(&b, tr(S_UNIT_KB, big)); }
        } else if (f->state == TC_RX_FILE_DONE) sb_str(&b, tr(S_RX_INSTALLED, big));
        else sb_str(&b, roomy ? tr(S_RX_REFUSED, big) : tr(rx_reason_text[f->reason < TC_RXR_COUNT ? f->reason : TC_RXR_FAILED], 0));
        const int sw = tc_text_width(st);
        tc_text(st, x0 + w - sw, y);
        rx_text(f->name, x0, y, w - sw - tc_font_w());
        y += rh;
        if (f->state == TC_RX_FILE_REFUSED && roomy) { rx_text(tc_receive_reason(f->reason, lang), x0 + 2 * tc_font_w(), y, w - 2 * tc_font_w()); y += rh; }
    }
}

void tc_receive_draw(const tc_rx_view *v) {
    static uint8_t qr[QR_MAX_SIDE * QR_MAX_SIDE] TC_BIG_BSS;
    static char qr_text[64] TC_BIG_BSS;
    static int qr_side;
    uint8_t saved_state[offsetof(tc_state_t, fb)];
    memcpy(saved_state, &tc, sizeof saved_state);
    const int W = tc_width(), H = tc_height(), big = W >= 320, roomy = H >= 120;
    tc_camera(0, 0);
    tc_clip_reset();
    tc_fillp(0);
    tc_fillp_opaque(0);
    tc_fillp_skip((const uint8_t[8]){0});
    tc_font(roomy ? 1 : 0);
    const int cw = tc_font_w(), rh = tc_font_h(), margin = W >= 160 ? 6 : 2, bar = rh + 2;
    tc_color(0);
    tc_rectfill(0, 0, W, H);
    tc_color(1);
    tc_rectfill(0, 0, W, bar);
    tc_color(0);
    tc_text(tr(S_RECEIVE, big), margin, 1);
    tc_color(1);
    int y = bar + (roomy ? 4 : 1);
    const int y_stop = H - rh - 1;
    if (v->ask >= 0 && v->ask < v->nfiles) {
        tc_text(v->files[v->ask].name, margin, y);
        y += rh + 2;
        y += rx_wrap(tr(S_RX_ASK, big), margin, y, W - 2 * margin, 1) * rh + 2;
        rx_wrap(tr(S_RX_ASK_KEYS, big), margin, y, W - 2 * margin, 1);
        memcpy(&tc, saved_state, sizeof saved_state);
        return;
    }
    int right = W - margin;
    if (v->ssid && roomy && W >= 300) {
        char text[sizeof qr_text];
        sbuf q = { text, 0, sizeof text };
        text[0] = 0;
        sb_str(&q, "WIFI:T:WPA;S:"); sb_str(&q, v->ssid); sb_str(&q, ";P:"); sb_str(&q, v->password ? v->password : ""); sb_str(&q, ";;");
        if (rx_cmp(text, qr_text)) { sbuf s = { qr_text, 0, sizeof qr_text }; qr_text[0] = 0; sb_str(&s, text); qr_side = tc_qr_encode(text, qr, sizeof qr); }
        int k = (H - bar - 8) / (qr_side + 8);
        if (k > 4) k = 4;
        if (qr_side && k >= 2) {                                     /* white margin around the QR code: the quiet zone of 4 modules */
            const int total = (qr_side + 8) * k, qx = W - margin - total, qy = bar + 4;
            tc_color(0);
            tc_rectfill(qx, qy, total, total);
            tc_color(1);
            for (int my = 0; my < qr_side; my++)
                for (int mx = 0; mx < qr_side; mx++)
                    if (qr[my * qr_side + mx]) tc_rectfill(qx + (mx + 4) * k, qy + (my + 4) * k, k, k);
            tc_rect(qx - 1, qy - 1, total + 2, total + 2);
            right = qx - 6;
        }
    }
    const int tw = right - margin;
    char line[96];
    if (!v->ssid) {
        tc_text(tr(S_RX_STARTING, big), margin, y);
    } else {
        sbuf b = { line, 0, sizeof line };
        line[0] = 0; sb_str(&b, "Wi-Fi"); sb_str(&b, tr(S_COLON, 1)); sb_str(&b, v->ssid);
        rx_text(line, margin, y, tw);
        y += rh;
        b.at = 0; line[0] = 0; sb_str(&b, tr(S_RX_PASSWORD, big)); sb_str(&b, tr(S_COLON, 1)); sb_str(&b, v->password ? v->password : "");
        rx_text(line, margin, y, tw);
        y += rh;
        const char *addr = v->address ? v->address : "";
        if (tw < tc_text_width(addr) + tc_text_width(tr(S_RX_ADDRESS, big)) + 2 * cw && !rx_prefix(addr, "http://")) addr += 7;
        b.at = 0; line[0] = 0; sb_str(&b, tr(S_RX_ADDRESS, big)); sb_str(&b, tr(S_COLON, 1)); sb_str(&b, addr);
        rx_text(line, margin, y, tw);
        y += rh + (roomy ? 2 : 0);
        if (roomy) y += rx_wrap(tr(S_RX_HOW, big), margin, y, tw, 1) * rh + 4;
        if (!v->nfiles) { tc_text(tr(S_RX_WAITING, big), margin, y); }
        else rx_files(v, margin, y, (y_stop - y) / rh, tw, big, roomy, rh);
    }
    tc_text(tr(S_RX_STOP, big), margin, y_stop);
    memcpy(&tc, saved_state, sizeof saved_state);
}
