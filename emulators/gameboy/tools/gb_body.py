"""Body of a Game Boy data cart, read by gb_prog.c: 16-byte header, ROM image, notices text.
[0] version = 1
[1] bit 0: the default picture mode is threshold (otherwise tones). The player's menu choice overrides the default.
[2..3] 0
[4..7] ROM length, u32 LE
[8..11] 0
[12..13] notices length, u16 LE
[14..15] 0
ROM: an unmodified .gb or .gbc file (no MBC, MBC1, MBC2, MBC3 with clock or MBC5, up to 1 MiB).
A .gbc file runs as on a DMG, without color."""
import struct

ROM_MAX = 1 << 20
NOTES_MAX = 4096


def body(rom: bytes, notes: bytes = b"", threshold: bool = False) -> bytes:
    if not 0x150 <= len(rom) <= ROM_MAX:
        raise ValueError(f"a Game Boy ROM is 336 bytes to {ROM_MAX} bytes, this one is {len(rom)}")
    if len(notes) > NOTES_MAX:
        raise ValueError(f"notices are {len(notes)} bytes, the most is {NOTES_MAX}")
    return struct.pack("<BBHIIHH", 1, 1 if threshold else 0, 0, len(rom), 0, len(notes), 0) + rom + notes
