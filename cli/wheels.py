#!/usr/bin/env python3
"""Packs the tiny9 tools of cli/dist/ into wheels for PyPI, one per system, so that `pip install tiny9` puts the `tiny9` command on the PATH.
usage: wheels.py OUT_DIR [TAG]      TAG, for example v1.0, must be the version in cli/src/tinyk.h"""
import base64
import hashlib
import re
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TAGS = {"linux-x86_64": "manylinux2014_x86_64.musllinux_1_1_x86_64", "linux-aarch64": "manylinux2014_aarch64.musllinux_1_1_aarch64",
        "macos-x86_64": "macosx_11_0_x86_64", "macos-aarch64": "macosx_11_0_arm64", "windows-x86_64": "win_amd64"}
README = """# tiny9

The command-line tool of [Tiny9](https://github.com/ablazered/tiny9), a free 1-bit game engine for ESP32 boards and the browser. It runs a game without a screen, checks it, takes screenshots and packs it into a cartridge.

```sh
pip install tiny9
tiny9 check game.lua --out out/
tiny9 docs ai
tiny9 examples
```

Games are written in Lua or in C. For C, install the compiler too: `pip install tiny9 ziglang`.

[Making a game with AI](https://github.com/ablazered/tiny9/blob/main/ai/README.md) and [the documentation](https://github.com/ablazered/tiny9/blob/main/docs/README.md) are in the repository.
"""


def wheel(version: str, system: str, tool: Path, out: Path) -> Path:
    info, tags = f"tiny9-{version}.dist-info", TAGS[system]
    platforms = "".join(f"Tag: py3-none-{t}\n" for t in tags.split("."))
    files = {
        f"tiny9-{version}.data/scripts/tiny9{tool.suffix}": tool.read_bytes(),
        f"{info}/METADATA": ("Metadata-Version: 2.1\nName: tiny9\n" f"Version: {version}\n" "Summary: Run, check and pack games for Tiny9, a 1-bit game engine for ESP32 boards and the browser\n"
                             "License: MIT\nProvides-Extra: c\nRequires-Dist: ziglang; extra == \"c\"\nProject-URL: Homepage, https://ablazered.github.io/tiny9/\nProject-URL: Source, https://github.com/ablazered/tiny9\n"
                             "Requires-Python: >=3.8\nDescription-Content-Type: text/markdown\n\n" + README).encode(),
        f"{info}/WHEEL": f"Wheel-Version: 1.0\nGenerator: tiny9 cli/wheels.py\nRoot-Is-Purelib: false\n{platforms}".encode(),
        f"{info}/licenses/LICENSE": (ROOT / "LICENSE").read_bytes(),
        f"{info}/licenses/LICENSES.txt": (ROOT / "LICENSES.txt").read_bytes(),
    }
    record = "".join(f"{name},sha256={base64.urlsafe_b64encode(hashlib.sha256(data).digest()).rstrip(b'=').decode()},{len(data)}\n" for name, data in files.items())
    files[f"{info}/RECORD"] = (record + f"{info}/RECORD,,\n").encode()
    path = out / f"tiny9-{version}-py3-none-{tags}.whl"
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for name, data in files.items():
            item = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))           # the same input gives the same file
            item.external_attr = (0o100755 if "/scripts/" in name else 0o100644) << 16
            item.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(item, data)
    return path


if __name__ == "__main__":
    out, version = Path(sys.argv[1]), re.search(r'TINYK_VERSION "([^"]+)"', (ROOT / "cli/src/tinyk.h").read_text())[1]
    if len(sys.argv) > 2 and sys.argv[2] != "v" + version:
        sys.exit(f"wheels.py: the tag is {sys.argv[2]}, cli/src/tinyk.h has {version}")
    out.mkdir(parents=True, exist_ok=True)
    for system in TAGS:
        tool = ROOT / "cli/dist" / f"tiny9-{system}{'.exe' if system.startswith('windows') else ''}"
        print(wheel(version, system, tool, out).name)
