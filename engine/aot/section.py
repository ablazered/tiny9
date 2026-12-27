CHIP = {"esp32s3": 1}
ABI = 1                              # Must match TC_AOT_ABI in core/aot.h.


def read_leb(b, p):
    r = s = 0
    while True:
        c = b[p]; p += 1
        r |= (c & 0x7F) << s; s += 7
        if not c & 0x80:
            return r, p
