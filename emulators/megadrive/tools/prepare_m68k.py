#!/usr/bin/env python3
"""Make a small 68000 core from Musashi (Karl Stenerud, MIT, https://github.com/kstenerud/Musashi).
Usage: prepare_m68k.py SRC OUT
SRC: a Musashi checkout at the pinned commit.
OUT: the directory for m68k.h, m68kcpu.h, m68kcpu.c, m68kops.c and m68kops.h.
CC: the C compiler for m68kmake, the code generator of Musashi."""
import os
import re
import shlex
import subprocess
import sys
from pathlib import Path

SRC, OUT = Path(sys.argv[1]), Path(sys.argv[2])
CC = shlex.split(os.environ.get("CC", "cc"))
OUT.mkdir(parents=True, exist_ok=True)


def sub(text: str, pattern: str, to: str, count: int = 1, flags: int = 0) -> str:
    text, n = re.subn(pattern, lambda m: m.expand(to) if "\\" in to else to, text, count=count, flags=flags)
    if not n:
        sys.exit(f"prepare.py: not found in Musashi: {pattern[:60]}")
    return text


subprocess.run([*CC, "-O1", "-w", str(SRC / "m68kmake.c"), "-o", str(OUT / "m68kmake")], check=True)
subprocess.run([str((OUT / "m68kmake").resolve()), str(OUT.resolve()), str((SRC / "m68k_in.c").resolve())], check=True, stdout=subprocess.DEVNULL)

ops = (OUT / "m68kops.c").read_text(encoding="latin-1").replace("#include <stdio.h>\n", "")
# Generator table rows are {handler, mask, match, {cycles of 5 processors}}. A row with 0 cycles for the 68000 is not a 68000 instruction.
ops, dropped = re.subn(r"^\t\{m68\w+ *, *\w+, *\w+, *\{ *0,[^\n]*\n", "", ops, flags=re.M)
if dropped < 100:
    sys.exit("prepare.py: the table of m68kmake looks different")
ops = ops.replace("#define NUM_CPU_TYPES 5", "#define NUM_CPU_TYPES 1").replace("cycles[NUM_CPU_TYPES]; /*", "cycles[5]; /*")
ops = sub(ops, r"void  \(\*m68ki_instruction_jump_table\[0x10000\]\)\(void\);[^\n]*", "unsigned short m68ki_instruction_jump_table[0x10000];")
ops = ops.replace("m68ki_instruction_jump_table[i] = m68k_op_illegal;", "m68ki_instruction_jump_table[i] = (unsigned short)(sizeof m68k_opcode_handler_table / sizeof *m68k_opcode_handler_table - 1);")
ops = re.sub(r"(m68ki_instruction_jump_table\[[^=]*\]) = ostruct->opcode_handler;", r"\1 = (unsigned short)(ostruct - m68k_opcode_handler_table);", ops)
ops = sub(ops, r"\{0, 0, 0, \{0, 0, 0, 0, 0\}\}", "{m68k_op_illegal, 0, 0, {0, 0, 0, 0, 0}}")
ops = sub(ops, r"/\* Build the opcode handler jump table \*/", "void m68ki_run_opcode(unsigned int ir) { m68k_opcode_handler_table[m68ki_instruction_jump_table[ir]].opcode_handler(); }\n\n/* Build the opcode handler jump table */")
(OUT / "m68kops.c").write_text(ops, encoding="latin-1")
hdr = (OUT / "m68kops.h").read_text(encoding="latin-1")
hdr = sub(hdr, r"extern void \(\*m68ki_instruction_jump_table\[0x10000\]\)\(void\);", "extern unsigned short m68ki_instruction_jump_table[0x10000];\nvoid m68ki_run_opcode(unsigned int ir);")
(OUT / "m68kops.h").write_text(hdr, encoding="latin-1")

h = (SRC / "m68kcpu.h").read_text(encoding="latin-1")
h = h.replace("#include <assert.h>\n", "")
h = h.replace('#include "softfloat/milieu.h"\n#include "softfloat/softfloat.h"\n', "")
h = sub(h, r"\tfloatx80 fpr\[8\];[^\n]*\n", "")
h = sub(h, r"#define CPU_TYPE\s+m68ki_cpu\.cpu_type", "#define CPU_TYPE CPU_TYPE_000")
h = sub(h, r"#define CPU_ADDRESS_MASK\s+m68ki_cpu\.address_mask", "#define CPU_ADDRESS_MASK 0x00ffffff")
h = re.sub(r"^\s*#include <setjmp\.h>\n", "", h, flags=re.M)
(OUT / "m68kcpu.h").write_text(h, encoding="latin-1")

c = (SRC / "m68kcpu.c").read_text(encoding="latin-1")
c = sub(c, r'#include "m68kfpu\.c"\n#include "m68kmmu\.h"[^\n]*\n', "")
c = sub(c, r"extern void \(\*m68ki_instruction_jump_table[^\n]*\n", "")
c = re.sub(r"^\s*#include <setjmp\.h>\n", "", c, flags=re.M)
c = re.sub(r"(\t\t\t)CPU_TYPE(\s+=)", r"\1m68ki_cpu.cpu_type\2", c)
c = re.sub(r"(\t\t\t)CPU_ADDRESS_MASK(\s+=)", r"\1m68ki_cpu.address_mask\2", c)
c = sub(c, r"\t\tcase M68K_CPU_TYPE_SCC68070:.*?\n\t\}\n\}", "\t}\n}", flags=re.S)
c = sub(c, r"\t\t\t/\* Record previous D/A register state \(in case of bus error\) \*/.*?\n\t\t\t\}\n", "", flags=re.S)
c = sub(c, r"\t\t\tint i;\n", "")
c = sub(c, r"m68ki_instruction_jump_table\[REG_IR\]\(\);", "m68ki_run_opcode(REG_IR);")
(OUT / "m68kcpu.c").write_text(c, encoding="latin-1")
(OUT / "m68k.h").write_text((SRC / "m68k.h").read_text(encoding="latin-1"), encoding="latin-1")
