#!/usr/bin/env python3
"""Write one small test ROM per board into DIR (mapper0.nes, mapper1.nes, ...).

Usage: mk_test_roms.py DIR
PRG marker: the first byte of a bank is 0x10 + bank. CHR marker: every byte is 0xA0 + bank.
The test code writes the results to zero page from $00 and sets $F0 to 0x55 when done.
expect.txt has one line per ROM: name, number of expected bytes, the bytes (decimal)."""
import sys
from pathlib import Path

PRG_MARK, CHR_MARK = 0x10, 0xA0


class Asm:
    def __init__(self, org: int):
        self.org, self.code, self.zp = org, bytearray(), 0

    def lda(self, v): self.code += bytes([0xA9, v])
    def lda_abs(self, a): self.code += bytes([0xAD, a & 255, a >> 8])
    def sta(self, a): self.code += bytes([0x8D, a & 255, a >> 8])
    def lsr(self): self.code += b"\x4A"
    def store(self): self.code += bytes([0x85, self.zp]); self.zp += 1

    def mmc1(self, addr, v):
        self.lda(v)
        for i in range(5):
            self.sta(addr)
            if i < 4: self.lsr()

    def ppu_read(self, ppu_addr):
        self.lda(ppu_addr >> 8); self.sta(0x2006); self.lda(ppu_addr & 255); self.sta(0x2006)
        self.lda_abs(0x2007); self.lda_abs(0x2007); self.store()              # The first read of $2007 returns the old content of the read buffer.

    def finish(self, vector_at: int) -> bytes:
        self.lda(0x55); self.code += bytes([0x85, 0xF0]); self.code += bytes([0x4C, (self.org + len(self.code)) & 255, (self.org + len(self.code)) >> 8])
        return bytes(self.code)


def ines(mapper: int, prg: bytes, chr_: bytes, battery: bool = False) -> bytes:
    h = bytes([0x4E, 0x45, 0x53, 0x1A, len(prg) // 16384, len(chr_) // 8192, (mapper & 15) << 4 | (2 if battery else 0) | 1, mapper & 0xF0]) + bytes(8)
    return h + prg + chr_


def prg_banks(n: int, size: int) -> list:
    return [bytearray([PRG_MARK + i] * size) for i in range(n)]


def put_code(bank: bytearray, at: int, code: bytes, org: int, vectors: bool = True):
    bank[at:at + len(code)] = code
    if vectors:
        bank[-6:] = bytes([0, 0, org & 255, org >> 8, 0, 0])


def mapper0() -> tuple:
    a = Asm(0xC100)
    a.lda_abs(0x8000); a.store(); a.lda_abs(0xC000); a.store()              # a 16 KB ROM: $8000 and $C000 are the same bank
    a.ppu_read(0x0000); a.ppu_read(0x1FFF)
    prg = prg_banks(1, 16384)[0]
    put_code(prg, 0x100, a.finish(0), 0xC100)
    return ines(0, bytes(prg), bytes([CHR_MARK] * 8192)), [PRG_MARK, PRG_MARK, CHR_MARK, CHR_MARK]


def mapper2() -> tuple:
    a = Asm(0xC100)
    for k in range(7):
        a.lda(k); a.sta(0x8000); a.lda_abs(0x8000); a.store()
    banks = prg_banks(8, 16384)
    put_code(banks[7], 0x100, a.finish(0), 0xC100)
    return ines(2, b"".join(map(bytes, banks)), b""), [PRG_MARK + k for k in range(7)]


def mapper3() -> tuple:
    a = Asm(0x8100)
    for k in range(4):
        a.lda(k); a.sta(0x8000); a.ppu_read(0x0000); a.ppu_read(0x1FFF)
    prg = bytearray(32768)
    put_code(prg, 0x100, a.finish(0), 0x8100)
    return ines(3, bytes(prg), b"".join(bytes([CHR_MARK + k] * 8192) for k in range(4))), [CHR_MARK + k for k in range(4) for _ in range(2)]


def mapper7() -> tuple:
    a = Asm(0x8100)                                                        # Every bank holds the same code: the board can power up in any bank, and the CPU keeps running across a bank switch.
    for k in range(4):
        a.lda(k); a.sta(0x8000); a.lda_abs(0x8000); a.store()
    code = a.finish(0)
    banks = [bytearray([PRG_MARK + k] * 32768) for k in range(4)]
    for bank in banks:
        put_code(bank, 0x100, code, 0x8100)
    return ines(7, b"".join(map(bytes, banks)), b""), [PRG_MARK + k for k in range(4)]


def mapper1() -> tuple:
    a = Asm(0xC100)
    a.lda(0x80); a.sta(0x8000)                                              # Reset the control register to its power-up value.
    a.mmc1(0x8000, 0x1E)                                                   # Control: PRG mode 3 (last bank fixed at $C000), two 4 KB CHR banks, vertical mirroring.
    for k in range(7):
        a.mmc1(0xE000, k); a.lda_abs(0x8000); a.store()
    for k in range(8):
        a.mmc1(0xA000, k); a.ppu_read(0x0000)
    banks = prg_banks(8, 16384)
    put_code(banks[7], 0x100, a.finish(0), 0xC100)
    chr_ = b"".join(bytes([CHR_MARK + k] * 4096) for k in range(8))
    return ines(1, b"".join(map(bytes, banks)), chr_), [PRG_MARK + k for k in range(7)] + [CHR_MARK + k for k in range(8)]


def mapper4() -> tuple:
    a = Asm(0xE100)
    for k in range(0, 14, 3):
        a.lda(6); a.sta(0x8000); a.lda(k); a.sta(0x8001); a.lda_abs(0x8000); a.store()
    for k in range(0, 14, 5):
        a.lda(7); a.sta(0x8000); a.lda(k); a.sta(0x8001); a.lda_abs(0xA000); a.store()
    for k in (0, 2, 8, 16, 30):
        a.lda(0); a.sta(0x8000); a.lda(k); a.sta(0x8001); a.ppu_read(0x0000)                    # R0: a 2 KB CHR bank. The bank number is in 1 KB units and is even.
    banks = prg_banks(16, 8192)
    put_code(banks[15], 0x100, a.finish(0), 0xE100)
    chr_ = b"".join(bytes([CHR_MARK + k] * 1024) for k in range(32))
    return ines(4, b"".join(map(bytes, banks)), chr_), [PRG_MARK + k for k in range(0, 14, 3)] + [PRG_MARK + k for k in range(0, 14, 5)] + [CHR_MARK + k for k in (0, 2, 8, 16, 30)]


def battery() -> tuple:
    a = Asm(0xE100)                                                        # Enable the RAM at $6000.
    a.lda(0x80); a.sta(0xA001); a.lda(0x42); a.sta(0x6000)
    banks = prg_banks(4, 8192)
    put_code(banks[3], 0x100, a.finish(0), 0xE100)
    return ines(4, b"".join(map(bytes, banks)), bytes(8192), battery=True), []


def picture() -> tuple:
    a = Asm(0xC100)
    a.lda(0x3F); a.sta(0x2006); a.lda(0); a.sta(0x2006); a.lda(0x21); a.sta(0x2007); a.lda(0x16); a.sta(0x2007)
    a.lda(0); a.sta(0x2006); a.sta(0x2006); a.sta(0x2005); a.sta(0x2005); a.lda(0x0A); a.sta(0x2001)
    prg = prg_banks(1, 16384)[0]
    put_code(prg, 0x100, a.finish(0), 0xC100)
    return ines(0, bytes(prg), bytes([0xF0] * 8 + [0] * 8184)), []


BOARDS = {"mapper0": mapper0, "mapper1": mapper1, "mapper2": mapper2, "mapper3": mapper3, "mapper4": mapper4, "mapper7": mapper7, "battery": battery, "picture": picture}


def main() -> int:
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    expect = {}
    for name, fn in BOARDS.items():
        rom, exp = fn()
        (out / f"{name}.nes").write_bytes(rom)
        expect[name] = exp
    (out / "expect.txt").write_text("".join(f"{n} {len(e)} {' '.join(map(str, e))}\n" for n, e in expect.items()))
    return 0


if __name__ == "__main__":
    sys.exit(main())
