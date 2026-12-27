"""The body of an NES data cart (target nes): a 16-byte header, the ROM image and the notices text.
The layout is defined here and read by nes_prog.c.
  [0]      version = 1
  [1]      bit 0: the default picture mode of the cart is threshold (if clear, the engine default, tones).
           The player's menu choice overrides the default.
  [2..3]   0
  [4..7]   ROM length, u32 little-endian
  [8..11]  0
  [12..13] notices length, u16 little-endian
  [14..15] 0
The ROM is an unmodified .nes file (iNES or NES 2.0, up to 1 MiB)."""
import struct

ROM_MAX = 1 << 20
NOTES_MAX = 4096


def check_rom(rom: bytes) -> None:
    if rom[:4] != b"NES\x1a":
        raise ValueError("not an NES ROM: no iNES header (NES, 1A)")
    if not 16 + 16384 <= len(rom) <= ROM_MAX:
        raise ValueError(f"an NES ROM is 16 400 bytes to {ROM_MAX} bytes, this one is {len(rom)}")
    nes2 = rom[7] >> 2 & 3 == 2
    prg = (rom[9] & 15) << 8 | rom[4] if nes2 else rom[4]
    if len(rom) < 16 + (512 if rom[6] & 4 else 0) + prg * 16384:
        raise ValueError("the file is shorter than its header says")


def body(rom: bytes, notes: bytes = b"", threshold: bool = False) -> bytes:
    check_rom(rom)
    if len(notes) > NOTES_MAX:
        raise ValueError(f"notices are {len(notes)} bytes, the most is {NOTES_MAX}")
    return struct.pack("<BBHIIHH", 1, 1 if threshold else 0, 0, len(rom), 0, len(notes), 0) + rom + notes
