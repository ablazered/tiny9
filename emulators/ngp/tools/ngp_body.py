"""Body of a data cart of the Neo Geo Pocket program (target ngp), read by ngp_prog.c.
16-byte header, then the ROM image, then the notices text.
  [0] version = 1    [1] bit 0: the default picture mode of the cart is the threshold mode    [2..3] 0
  [4..7] ROM length, u32 little-endian    [8..11] 0    [12..13] notices length, u16 little-endian    [14..15] 0
The ROM is an unchanged .ngp, .ngc or .ngpc file of at most 4 MiB."""
import struct

EXTENSIONS = (".ngp", ".ngc", ".ngpc")
ROM_MAX = 4 << 20
NOTES_MAX = 4096


def body(rom: bytes, notes: bytes = b"", threshold: bool = True) -> bytes:
    if not 64 <= len(rom) <= ROM_MAX:
        raise ValueError(f"a ROM is 64 to {ROM_MAX} bytes, this one is {len(rom)}")
    if rom[0x23] not in (0, 0x10):
        raise ValueError("not a Neo Geo Pocket ROM (byte 0x23 is neither 0 nor 0x10)")
    if len(notes) > NOTES_MAX:
        raise ValueError(f"notices are {len(notes)} bytes, the most is {NOTES_MAX}")
    return struct.pack("<BBHIIHH", 1, threshold, 0, len(rom), 0, len(notes), 0) + rom + notes
