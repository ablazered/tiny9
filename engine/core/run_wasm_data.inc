/* Only the first recorded error is kept, so an empty message keeps the error that report() stored. */
static int data_fail(int code, const char *msg) {
    tc_run_abort("wasm", msg);
    return code;
}

static TC_STATE int file_kind = -1;                 /* The index of the file extension in the program's `opens` list while a user's file is passed to the program, otherwise -1. */

int tc_run_wasm_data(const uint8_t *body, uint32_t len) {
    IM3Function buffer = NULL, start = NULL, file = NULL;
    if (native && !tc_run_error()) {
        int r = tc_host_wasm_data(body, len, file_kind);
        if (r) tc_run_abort("wasm", "");
        return r;
    }
    if (!rt || tc_run_error()) return TC_DATA_NO_EXPORTS;
    if (file_kind >= 0) {                                   /* cart_file(k) tells the program that the bytes are a file of kind k, so the file needs no header of its own. */
        int32_t refused = 0;
        if (m3_FindFunction(&file, rt, "cart_file") || !is_i32_to_i32(file)) return data_fail(TC_DATA_NO_EXPORTS, "the program does not export cart_file(i32) -> i32: it opens no user's files");
        M3Result fr = call_i32(file, 1, (uint32_t)file_kind, &refused);
        if (fr) { report(fr); return data_fail(TC_DATA_TRAP, ""); }
        if (refused) return data_fail(TC_DATA_NO_EXPORTS, "the program does not take a file of this kind");
    }
    if (m3_FindFunction(&start, rt, "cart_start") || !is_i32_to_i32(start)
        || (body && (m3_FindFunction(&buffer, rt, "cart_buffer") || !is_i32_to_i32(buffer))))
        return data_fail(TC_DATA_NO_EXPORTS, body ? "the program does not export cart_buffer(i32) -> i32 and cart_start(i32) -> i32" : "the program does not export cart_start(i32) -> i32");
    int32_t off = 0, result = 0;
    M3Result r = 0;
    if (body) {                                             /* A ranged cart has no body. The program reads the data with data_read(""). */
        r = call_i32(buffer, 1, len, &off);
        if (r) {
            report(r);
            return data_fail(TC_DATA_TRAP, "");
        }
        if (off == 0) return data_fail(TC_DATA_TOO_BIG, "cart data is too big for this program");
        uint32_t mem_size;
        uint8_t *mem = m3_GetMemory(rt, &mem_size, 0);      /* Get the memory after the call, because the call can grow the memory. */
        if (!mem || (uint32_t)off > mem_size || len > mem_size - (uint32_t)off)
            return data_fail(TC_DATA_BAD_OFFSET, "cart_buffer returned a block outside the program's memory");
        memcpy(mem + off, body, len);
    }
    r = call_i32(start, 1, len, &result);
    if (r) {
        report(r);
        return data_fail(TC_DATA_TRAP, "");
    }
    if (result) {
        char msg[64];
        snprintf(msg, sizeof msg, "the program refused the cart data (code %d)", (int)result);
        data_fail(0, msg);
    }
    return result;
}

int tc_run_wasm_file(const uint8_t *body, uint32_t len, int kind) {
    file_kind = kind;
    int r = tc_run_wasm_data(body, len);
    file_kind = -1;
    return r;
}
