/* The final name is only written by renaming a complete, closed file, so a power cut is harmless. */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "tc.h"
#include "upload.h"

static int hexv(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

int t9_up_name(const char *raw, char *out) {
    size_t n = 0;
    for (size_t i = 0; raw[i]; i++) {
        int c = raw[i];
        if (c == '%' && hexv(raw[i + 1]) >= 0 && hexv(raw[i + 2]) >= 0) { c = hexv(raw[i + 1]) * 16 + hexv(raw[i + 2]); i += 2; }
        else if (c == '+') c = ' ';
        if (n >= T9_UP_NAME_MAX || c < 0x20 || c > 0x7E || strchr("/\\:*?\"<>|;`{}^", c)) return -1;
        out[n++] = (char)c;
    }
    out[n] = 0;
    if (!n || out[0] == '.' || out[0] == ' ' || out[n - 1] == '.' || out[n - 1] == ' ') return -1;
    return 0;
}

int t9_up_ext(const char *name, char *ext) {
    const char *dot = strrchr(name, '.');
    if (!dot || !dot[1] || strlen(dot + 1) > 8) return -1;
    size_t n = 0;
    for (dot++; *dot; dot++, n++) {
        if (!isalnum((unsigned char)*dot)) return -1;
        ext[n] = (char)tolower((unsigned char)*dot);
    }
    ext[n] = 0;
    return 0;
}

int t9_up_put(const t9_up_io *io, const char *name, uint64_t len, uint64_t max) {
    uint8_t *piece = io->buffer;
    char part[T9_UP_NAME_MAX + 8];
    snprintf(part, sizeof part, "%s.part", name);
    if (len == 0) return TC_RXR_NOT_CART;
    if (len > max) return TC_RXR_BIG;
    if (len > io->room(io->ctx)) return TC_RXR_ROOM;
    int open = 0, reason = 0, is_cart = 0;
    uint64_t done = 0;
    while (done < len && !reason) {
        size_t want = len - done < T9_UP_PIECE ? (size_t)(len - done) : T9_UP_PIECE;
        size_t got = 0;
        while (got < want) {
            int r = io->recv(io->ctx, piece + got, want - got);
            if (r <= 0) { reason = TC_RXR_FAILED; break; }
            got += (size_t)r;
        }
        if (reason) break;
        if (!done) {
            is_cart = got >= 4 && !memcmp(piece, "TCRT", 4);
            if ((reason = io->admit(io->ctx, name, piece, got)) != 0) break;
            if (io->file_open(io->ctx, part)) { reason = TC_RXR_FAILED; break; }
            open = 1;
        }
        if (io->file_write(io->ctx, piece, got)) { reason = TC_RXR_ROOM; break; }
        done += got;
        io->progress(io->ctx, (uint32_t)done, (uint32_t)len);
    }
    if (open && io->file_close(io->ctx) && !reason) reason = TC_RXR_FAILED;
    if (!reason) reason = io->finish(io->ctx, name, part, is_cart);
    if (!reason && io->file_rename(io->ctx, part, name)) reason = TC_RXR_FAILED;
    if (reason && open) io->file_remove(io->ctx, part);
    return reason;
}
