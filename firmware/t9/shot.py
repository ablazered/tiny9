#!/usr/bin/env python3
"""Usage: shot.py PORT OUT.png
Saves a board's framebuffer as a PNG (black is ink). Needs the debug shell."""
import base64, struct, sys, time, zlib

def _once(ser, data, size, crc, timeout):
    ser.reset_input_buffer()
    for i in range(0, len(data), 512):
        ser.write(data[i:i + 512]); ser.flush()
    out, buf, begin = [], b"", time.time()
    echo, bad = False, None
    while time.time() < begin + timeout:
        buf += ser.read(4096)
        while b"\n" in buf:
            l, buf = buf.split(b"\n", 1)
            l = l.decode("utf-8", "replace").strip()
            if l.startswith("RXERR"): bad = l
            elif l.startswith("RX len="):
                echo = True
                if l != f"RX len={size} crc={crc:08x}": bad = f"echo differs: {l}"
            else: out.append(l)
            if l == "DONE": return (None, bad) if bad else (out, None)
        if not echo and not bad and time.time() - begin > 3.0: return None, "no echo"
    return None, "no DONE"

def command(ser, line, timeout=30.0, tries=4):
    raw = line.encode()
    crc = zlib.crc32(raw) & 0xFFFFFFFF
    data = raw + f"*{crc:08x}\n".encode()
    why = ""
    for _ in range(tries):
        out, why = _once(ser, data, len(raw), crc, timeout)
        if out is not None: return out
        if why == "no DONE": break
    raise TimeoutError(f"no DONE after {line!r} ({why})")

def parse_shot(lines):
    head = next((l for l in lines if l.startswith("SHOT ")), None)
    if head is None: raise ValueError("no SHOT header")
    f = dict(kv.split("=") for kv in head.split()[1:])
    w, h, stride, n, lines_n, crc = int(f["w"]), int(f["h"]), int(f["stride"]), int(f["bytes"]), int(f["lines"]), int(f["crc32"], 16)
    parts = {}
    for l in lines:
        if l.startswith("SHOTL "):
            _, i, b64 = l.split(" ", 2)
            parts[int(i)] = base64.b64decode(b64, validate=True)
    if sorted(parts) != list(range(lines_n)): raise ValueError(f"lines missing: have {len(parts)} of {lines_n}")
    raw = b"".join(parts[i] for i in range(lines_n))
    if len(raw) != n: raise ValueError(f"length {len(raw)}, expected {n}")
    if zlib.crc32(raw) != crc: raise ValueError(f"crc32 {zlib.crc32(raw):08x}, expected {crc:08x}")
    if not any(l.startswith("SHOTEND ") for l in lines): raise ValueError("no SHOTEND")
    return w, h, stride, int(f["inverted"]), raw

def write_png(path, w, h, stride, inverted, raw):
    rows = bytearray()
    for y in range(h):
        row = raw[y * stride:(y + 1) * stride]
        row = bytes(b ^ 0xFF for b in row) if not inverted else bytes(row)      # PNG 0 is black, but ink is bit 1 in the framebuffer.
        rows += b"\x00" + row[:(w + 7) // 8]
    def chunk(t, d): c = struct.pack(">I", len(d)) + t + d; return c + struct.pack(">I", zlib.crc32(t + d))
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 1, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b"")
    open(path, "wb").write(png)

def main():
    if len(sys.argv) != 3: sys.exit(__doc__)
    import serial
    ser = serial.Serial()
    ser.port, ser.baudrate, ser.timeout = sys.argv[1], 115200, 0.2
    ser.open()
    ser.rts = False                                    # Clear RTS before DTR. Opening the port raises both, and DTR low with RTS high resets the chip through the boards' USB-serial bridge.
    ser.dtr = False
    err = None
    for _ in range(3):
        try:
            write_png(sys.argv[2], *parse_shot(command(ser, "shot")))
            print(f"wrote {sys.argv[2]}")
            return
        except (ValueError, TimeoutError) as e:
            err = e
    sys.exit(f"shot failed: {err}")

if __name__ == "__main__":
    main()
