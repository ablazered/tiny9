static int help_ok(const uint8_t *p, uint32_t n, uint32_t max, tc_cart_text *out, int newline) {
    if (out->n || n == 0 || n > max || !text_ok(p, n, newline)) return 0;
    out->p = p;
    out->n = (uint16_t)n;
    return 1;
}

int tc_cart_difficulty_ok(const uint8_t *p, uint32_t n) { return tc_cart_difficulty_shape(p, n) && text_ok(p, n, 0); }

static int tlvs(cur_t *c, tc_cart_info *ci) {
    int seen_version = 0, seen_needs = 0;
    while (c->left) {
        if (c->left < 3) return TC_CART_BAD_FIELD;
        uint32_t n = rd16(c->p + 1);
        if (c->left - 3 < n) return TC_CART_BAD_FIELD;
        if (c->p[0] == TC_CART_TLV_VERSION) {
            if (n != 4 || seen_version) return TC_CART_BAD_FIELD;
            ci->version = rd32(c->p + 3);
            seen_version = 1;
        } else if (c->p[0] == TC_CART_TLV_NEEDS) {
            if ((n != 8 && n != 9) || seen_needs || !(ci->flags & TC_CART_FLAG_CRITICAL_TLV)) return TC_CART_BAD_FIELD;
            ci->need.w = (uint16_t)rd16(c->p + 3);
            ci->need.h = (uint16_t)rd16(c->p + 5);
            ci->need.heap_kb = (uint16_t)rd16(c->p + 7);
            ci->need.pool_kb = (uint16_t)rd16(c->p + 9);
            if ((ci->need.w == 0) != (ci->need.h == 0)) return TC_CART_BAD_FIELD;
            if (n == 9) {                                              /* Ninth byte 1: the screen size is a minimum and the program gets the device screen. A fixed size is written as 8 bytes. */
                if (c->p[11] != 1 || !ci->need.w) return TC_CART_BAD_FIELD;
                ci->need.min = 1;
            }
            seen_needs = 1;
        } else if (c->p[0] == TC_CART_TLV_AOT) {
            const uint8_t *v = c->p + 3;
            if (n != TC_CART_AOT_TLV_LEN || ci->aot.part_len || ci->type != TC_CART_WASM || !(ci->flags & TC_CART_FLAG_CRITICAL_TLV)) return TC_CART_BAD_FIELD;
            ci->aot = (tc_cart_aot){ .chip = v[0], .abi = (uint16_t)rd16(v + 1), .mem_bytes = rd32(v + 3), .elf_len = rd32(v + 7), .part_len = rd32(v + 11), .crc32 = rd32(v + 15) };
            if (!ci->aot.elf_len || !ci->aot.part_len) return TC_CART_BAD_FIELD;
        } else if (c->p[0] == TC_CART_TLV_HINTS) {
            if (n != 1 || c->p[3] != 1 || ci->hints || ci->type == TC_CART_DATA || !(ci->flags & TC_CART_FLAG_CRITICAL_TLV)) return TC_CART_BAD_FIELD;
            ci->hints = 1;
        } else if (c->p[0] == TC_CART_TLV_SHELF) {
            tc_cart_text t = {0};
            if (ci->shelf[0] || !help_ok(c->p + 3, n, TC_CART_SHELF_MAX, &t, 0)) return TC_CART_BAD_FIELD;
            for (uint32_t i = 0; i < t.n; i++) ci->shelf[i] = (char)t.p[i];
            ci->shelf[t.n] = 0;
        } else if (c->p[0] == TC_CART_TLV_COVER) {
            uint32_t w = n >= 4 ? rd16(c->p + 3) : 0, h = n >= 4 ? rd16(c->p + 5) : 0;
            if (ci->cover.bits || w < 1 || w > TC_COVER_W_MAX || h < 1 || h > TC_COVER_H_MAX || n != 4 + (w + 7) / 8 * h) return TC_CART_BAD_FIELD;
            ci->cover = (tc_cart_cover){ c->p + 7, (uint16_t)w, (uint16_t)h };
        } else if (c->p[0] == TC_CART_TLV_HOW) {
            if (!help_ok(c->p + 3, n, TC_CART_HOW_MAX, &ci->how, 1)) return TC_CART_BAD_FIELD;
        } else if (c->p[0] == TC_CART_TLV_CONTROLS) {
            if (!help_ok(c->p + 3, n, TC_CART_CONTROLS_MAX, &ci->controls, 1)) return TC_CART_BAD_FIELD;
        } else if (c->p[0] == TC_CART_TLV_DIFFICULTY) {
            if (!help_ok(c->p + 3, n, TC_CART_DIFF_MAX, &ci->difficulty, 0) || !tc_cart_difficulty_ok(c->p + 3, n)) return TC_CART_BAD_FIELD;
        } else if (c->p[0] == TC_CART_TLV_MADE_WITH) {
            if (!help_ok(c->p + 3, n, TC_CART_MADE_MAX, &ci->made_with, 0)) return TC_CART_BAD_FIELD;
        } else if (c->p[0] == TC_CART_TLV_FILE) {
            if (ci->type != TC_CART_DATA || !help_ok(c->p + 3, n, TC_OPENS_NAME_MAX, &ci->file, 0) || tc_cart_opens_shape(c->p + 3, n) != 1) return TC_CART_BAD_FIELD;
        } else if (c->p[0] == TC_CART_TLV_OPENS) {
            if (!help_ok(c->p + 3, n, TC_CART_OPENS_MAX, &ci->opens, 0) || !tc_cart_opens_shape(c->p + 3, n)) return TC_CART_BAD_FIELD;
        } else if (c->p[0] >= TC_CART_TLV_CRITICAL && c->p[0] <= TC_CART_TLV_CRITICAL_LAST) return TC_CART_TOO_NEW;
        c->p += 3 + n; c->left -= 3 + n;
    }
    return TC_CART_OK;
}

