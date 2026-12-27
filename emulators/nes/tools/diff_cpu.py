#!/usr/bin/env python3
"""Run the same ROMs in BUILD/diff_fast and BUILD/diff_slow (made by build_native.sh). Both must print the same lines.
Usage: diff_cpu.py BUILD
Exit 1 on the first difference."""
import random
import subprocess
import sys
from pathlib import Path

OFFICIAL = [0x09, 0x05, 0x15, 0x0D, 0x1D, 0x19, 0x01, 0x11, 0x29, 0x25, 0x2D, 0x49, 0x45, 0x4D, 0x69, 0x65, 0x6D, 0x7D, 0xE9, 0xE5, 0xED, 0xC9, 0xC5, 0xCD, 0xE0, 0xC0, 0xA9, 0xA5, 0xAD, 0xBD, 0xB9, 0xA1, 0xB1,
            0xA2, 0xA0, 0x85, 0x8D, 0x9D, 0x99, 0x81, 0x91, 0x86, 0x84, 0xE6, 0xEE, 0xC6, 0xCE, 0x06, 0x0E, 0x46, 0x4E, 0x26, 0x66, 0x0A, 0x4A, 0x2A, 0x6A, 0xE8, 0xC8, 0xCA, 0x88, 0xAA, 0x8A, 0xA8, 0x98,
            0xBA, 0x9A, 0x18, 0x38, 0x58, 0x78, 0xB8, 0xEA, 0x48, 0x08, 0x68, 0x28, 0x10, 0x30, 0x50, 0x70, 0x90, 0xB0, 0xD0, 0xF0, 0x4C, 0x20, 0x60, 0x24, 0x2C]
HIGH = [0, 0, 1, 2, 3, 0x20, 0x20, 0x40, 0x40, 0x60, 0x80, 0x90, 0xC0, 0xE0]


def random_rom(i: int) -> bytes:
    rnd = random.Random(1000 + i)
    if i % 3 == 0:
        prg = bytearray(rnd.randrange(256) for _ in range(32768))
    else:
        b = bytearray()
        while len(b) < 32768:
            b.append(rnd.choice(OFFICIAL))
            hi = rnd.choice(HIGH) if i % 3 == 2 and rnd.random() < 0.5 else rnd.randrange(256)
            b += bytes([rnd.randrange(256), hi])
        prg = b[:32768]
    prg[0x7FFA:0x8000] = bytes([rnd.randrange(256), 0x80 | rnd.randrange(0x7F), 0x00, 0x80, rnd.randrange(256), 0x80 | rnd.randrange(0x7F)])
    return bytes([0x4E, 0x45, 0x53, 0x1A, 2, 1, 0, 0] + [0] * 8) + bytes(prg) + bytes(rnd.randrange(256) for _ in range(8192))


def irq_rom() -> bytes:
    code = bytes([0x78, 0xA2, 0xFF, 0x9A, 0xA9, 0x00, 0x8D, 0x17, 0x40, 0x58,       # $C000: SEI, LDX #$FF, TXS, LDA #0, STA $4017, CLI
                  0xE6, 0x10, 0xA5, 0x10, 0x29, 0x3F, 0xD0, 0x08,                   # $C00A: INC $10, LDA $10, AND #$3F, BNE $C01A
                  0x78, 0xA0, 0x00, 0xC8, 0xD0, 0xFD, 0x58, 0xEA,                   # $C012: SEI, LDY #0, INY, BNE $C015, CLI, NOP
                  0xE6, 0x13, 0x4C, 0x0A, 0xC0])                                    # $C01A: INC $13, JMP $C00A
    prg = bytearray(16384)
    prg[:len(code)] = code
    prg[0x30:0x36] = bytes([0xE6, 0x11, 0xAD, 0x15, 0x40, 0x40])                      # $C030: INC $11, LDA $4015, RTI
    prg[0x40] = 0x40                                                                  # $C040: RTI
    prg[-6:] = bytes([0x40, 0xC0, 0x00, 0xC0, 0x30, 0xC0])                            # NMI, RESET, IRQ
    return bytes([0x4E, 0x45, 0x53, 0x1A, 1, 1, 0, 0] + [0] * 8) + bytes(prg) + bytes(8192)


def same(build: Path, rom: Path, frames: int, draw: int) -> bool:
    out = [subprocess.run([str(build / b), str(rom), str(frames), str(draw)], capture_output=True, text=True).stdout for b in ("diff_slow", "diff_fast")]
    return bool(out[0]) and out[0] == out[1]


def main() -> int:
    build = Path(sys.argv[1])
    runs = [(r, 600, 1) for r in sorted((build / "testroms").glob("*.nes"))]
    runs += [(g, 1500, d) for g in sorted((build / "src/games").glob("*.nes")) for d in (1, 3)]
    work = build / "diff_roms"
    work.mkdir(exist_ok=True)
    for i in range(60):
        p = work / f"random{i}.nes"
        p.write_bytes(random_rom(i))
        runs.append((p, 150, 1))
    p = work / "irq.nes"
    p.write_bytes(irq_rom())
    runs.append((p, 300, 1))
    for rom, frames, draw in runs:
        if not same(build, rom, frames, draw):
            print(f"FAIL diff_cpu: {rom.name} ({frames} frames, a picture every {draw}): the fast CPU loop differs from the original")
            return 1
    print(f"diff_cpu: the fast CPU loop gives the same frames as the original loop: {len(runs)} runs (test ROMs, games, random ROMs, the IRQ ROM)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
