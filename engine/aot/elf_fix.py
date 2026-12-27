"""Usage: elf_fix.py FILE.elf
Fix the image in place for the loader (components/elf_loader) and check the image.
Remove R_XTENSA_NONE relocations from .rela.dyn, because the loader rejects them.
Exit with status 1 if the address of an allocated section with file bytes differs from its file offset (the loader requires equal values)."""
import struct
import sys

d = bytearray(open(sys.argv[1], "rb").read())
shoff, = struct.unpack_from("<I", d, 0x20)
shentsize, shnum, shstrndx = struct.unpack_from("<HHH", d, 0x2E)
at = lambda i: shoff + i * shentsize
sec = [struct.unpack_from("<IIIIIIIIII", d, at(i)) for i in range(shnum)]
names = bytes(d[sec[shstrndx][4]:])
nm = lambda s: names[s[0]:names.index(0, s[0])].decode()
for i, s in enumerate(sec):
    name, typ, flags, addr, off, size = s[:6]
    if flags & 2 and typ != 8 and addr != off:                      # SHF_ALLOC, not NOBITS
        sys.exit(f"elf_fix.py: section {nm(s)} is at address {addr:#x} but offset {off:#x}")
    if typ == 4:
        rel = [bytes(d[off + k * 12:off + k * 12 + 12]) for k in range(size // 12)]
        keep = [r for r in rel if struct.unpack_from("<III", r)[1] & 255]
        if len(keep) != len(rel):
            d[off:off + size] = b"".join(keep) + bytes(size - 12 * len(keep))
            struct.pack_into("<I", d, at(i) + 20, 12 * len(keep))      # sh_size
            for j, t in enumerate(sec):                                # DT_RELASZ (tag 8) in the dynamic section
                if t[1] == 6:
                    for p in range(t[4], t[4] + t[5], 8):
                        if struct.unpack_from("<I", d, p)[0] == 8:
                            struct.pack_into("<I", d, p + 4, 12 * len(keep))
open(sys.argv[1], "wb").write(d)
