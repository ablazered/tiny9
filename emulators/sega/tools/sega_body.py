"""Body of a data cart of the Sega program (target sega): 16-byte header, then the ROM image, then the notices text.
[0] version = 1
[1] bit 0: the threshold picture mode is the default for this cart. Bit 1: PAL machine (50 frames a second).
[2] machine: 0 Master System, 1 Game Gear, 2 SG-1000
[3] 0
[4..7] ROM length, u32 little-endian
[8..11] 0
[12..13] notices length, u16 little-endian
[14..15] 0
The ROM is an unmodified .sms, .gg or .sg file of at most 1 MiB."""
import struct

MACHINES = {".sms": 0, ".gg": 1, ".sg": 2}
ROM_MAX = 1 << 20
NOTES_MAX = 4096


def body(rom: bytes, ext: str, notes: bytes = b"", threshold: bool = False, pal: bool = False) -> bytes:
    if ext not in MACHINES:
        raise ValueError(f"unknown extension {ext} (known: {' '.join(MACHINES)})")
    if not 1024 <= len(rom) <= ROM_MAX + 512:
        raise ValueError(f"a ROM is 1024 to {ROM_MAX} bytes, this one is {len(rom)}")
    if len(notes) > NOTES_MAX:
        raise ValueError(f"notices are {len(notes)} bytes, the most is {NOTES_MAX}")
    return struct.pack("<BBBBIIHH", 1, threshold | pal << 1, MACHINES[ext], 0, len(rom), 0, len(notes), 0) + rom + notes
