"""The body of a data cart of the Mega Drive program (target megadrive). md_prog.c reads this layout:
16-byte header, then the ROM image, then the notices text.
  [0] version = 1    [1] bit 0: threshold picture mode is the default of the cart    [2..3] 0
  [4..7] ROM length, u32 little-endian    [8..11] 0    [12..13] notices length, u16 little-endian    [14..15] 0
The ROM is an unchanged .md, .gen or .bin file of at most 5 MiB (a .smd file is converted here)."""
import struct

EXTENSIONS = (".md", ".gen", ".bin", ".smd")
ROM_MAX = 5 << 20
NOTES_MAX = 4096


def from_smd(d: bytes) -> bytes:
    d, out = d[512:], bytearray()
    for i in range(0, len(d) - 0x3FFF, 0x4000):
        b = bytearray(0x4000)
        b[1::2], b[0::2] = d[i:i + 0x2000], d[i + 0x2000:i + 0x4000]
        out += b
    return bytes(out)


def body(rom: bytes, ext: str, notes: bytes = b"", threshold: bool = False) -> bytes:
    if ext not in EXTENSIONS:
        raise ValueError(f"unknown extension {ext} (known: {' '.join(EXTENSIONS)})")
    if ext == ".smd" or (len(rom) % 0x4000 == 512 and rom[8:10] == b"\xAA\xBB"):
        rom = from_smd(rom)
    elif len(rom) % 0x4000 == 512:          # the header of a copier
        rom = rom[512:]
    if not 1024 <= len(rom) <= ROM_MAX:
        raise ValueError(f"a ROM is 1024 to {ROM_MAX} bytes, this one is {len(rom)}")
    if b"SEGA" not in (rom[0x100:0x104], rom[0x101:0x105]):
        raise ValueError("not a Mega Drive ROM (no SEGA at 0x100)")
    if len(notes) > NOTES_MAX:
        raise ValueError(f"notices are {len(notes)} bytes, the most is {NOTES_MAX}")
    return struct.pack("<BBBBIIHH", 1, threshold, 0, 0, len(rom), 0, len(notes), 0) + rom + notes
