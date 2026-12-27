import re, sys, pathlib

d = pathlib.Path(sys.argv[1])

def edit(name, fn):
    p = d / name
    s = p.read_text()
    s2 = fn(s)
    assert s2 != s, name
    p.write_text(s2)

def sub1(s, pat, rep, flags=re.S):
    new, n = re.subn(pat, lambda m: rep, s, count=1, flags=flags)
    assert n == 1, pat
    return new

def arduboy2_cpp(s):
    # Skip the boot logo, because bootLogo() blocks during engine startup.
    s = sub1(s, r"  bootLogo\(\);\n  // alternative", "  // (shim) boot logo skipped\n  // alternative")
    s = sub1(s, r"void Arduboy2::begin\(\)\n\{\n  beginDoFirst\(\);\n\n  bootLogo\(\);", "void Arduboy2::begin()\n{\n  beginDoFirst();\n\n  // (shim) boot logo skipped")
    s = sub1(s, r"  uint16_t row_offset;\n  uint8_t bit;\n\n  asm volatile\n  \(.*?\n  \);\n  uint8_t data = sBuffer\[row_offset\] \| bit;",
             "  ab_pixels++;   // (shim) the AVR spends ~3.5 us per call: charged to the virtual clock (ab_rt.cpp)\n  uint16_t row_offset = (uint16_t)(y >> 3) * WIDTH + x;\n  uint8_t bit = (uint8_t)(1 << (y & 7));\n  uint8_t data = sBuffer[row_offset] | bit;")
    s = sub1(s, r"bool Arduboy2Base::nextFrame\(\)\n\{.*?\n\}\n",
             "bool Arduboy2Base::nextFrame()\n{\n  if (!ab_frame_due(eachFrameMillis)) {\n    idle();\n    return false;\n  }\n  frameCount++;\n  return true;\n}\n")
    s = sub1(s, r"  uint8_t\* bPtr = sBuffer;\n\n  asm volatile\n  \(.*?\n  \);\n", "  memset(sBuffer, color ? 0xFF : 0, sizeof sBuffer);\n")
    s = sub1(s, r'#include "Arduboy2.h"\n', '#include "Arduboy2.h"\n#include "ab_rt.h"\n')
    return s

def audio_cpp(s):
    s = sub1(s, r"  // fire up audio pins.*?  audio_enabled = true;", "  audio_enabled = true;")
    s = sub1(s, r"  // shut off audio pins.*?\n#endif\n}", "}")
    return s

edit("Arduboy2.cpp", arduboy2_cpp)
edit("Arduboy2Audio.cpp", audio_cpp)
# Sprites (AVR asm) and SpritesB (C) have one API, so the C code is compiled under both names.
b = (d / "SpritesB.cpp").read_text()
(d / "Sprites.cpp").write_text(b.replace("SpritesB", "Sprites"))
