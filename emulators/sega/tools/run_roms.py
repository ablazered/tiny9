#!/usr/bin/env python3
"""Runs open test ROMs in the headless machine.

Usage: run_roms.py RUNNER BUILD_DIR [zexall]

The ROMs are fetched at pinned hashes into BUILD_DIR/testroms. Without a network the test is skipped (SKIP).
zexall runs only on request and takes about 6 minutes.
Runs FluBBa's SMS VDP Test 1.31 and Maxim's SMS port of ZEXALL 0.21 in the headless machine."""
import io
import re
import subprocess
import sys
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent.parent.parent / "engine" / "tools"))
import fetch  # noqa: E402

VDP = ("https://www.smspower.org/uploads/Homebrew/SMSVDPTest-SMS-1.31.zip", "6b8f113e54c084d542ae2f87951451724b4dfa85eae95f3b9a5121e6b1bd1179")
ZEX = ("https://github.com/maxim-zhao/zexall-sms/releases/download/v0.21/ZEXALL-SMS-0.21.zip", "704e39402516fba832b923395c7579b617896e1f00d2f036696342ab4b5fde7c")
PAGES = {"data": (691, "08a95afc"), "misc": (1091, "53fb2f32"), "sprite": (1491, "6f00d521"), "X scroll": (1891, "69ba9f39")}
PRESS = "300:4:1,700:4:1,1100:4:1,1500:4:1"


def member(pin: tuple[str, str], name: str, folder: Path) -> Path:
    data = fetch.http(*pin, folder / pin[0].rsplit("/", 1)[1])
    path = folder / name
    path.write_bytes(zipfile.ZipFile(io.BytesIO(data)).read(name))
    return path


def main() -> int:
    runner, folder, fail = sys.argv[1], Path(sys.argv[2]) / "testroms", 0
    folder.mkdir(parents=True, exist_ok=True)
    try:
        rom = member(VDP, "VDPTEST.sms", folder)
        for page, (frames, want) in PAGES.items():
            out = subprocess.run([runner, str(rom), "--frames", str(frames), "--press", PRESS], capture_output=True, text=True).stdout
            got = re.search(r"hash=(\w+)", out)
            ok = got is not None and got.group(1) == want
            print(f"{'PASS' if ok else 'FAIL'} VDPTEST {page}: hash {got.group(1) if got else '-'}")
            fail += not ok
        if "zexall" in sys.argv[3:]:
            out = subprocess.run([runner, str(member(ZEX, "zexall.sms", folder)), "--text", "--frames", "3000000"], capture_output=True, text=True).stdout
            passed, ok = len(re.findall(r" OK$", out, re.M)), "Tests complete" in out and "ERROR" not in out and "CRC" not in out
            print(f"{'PASS' if ok else 'FAIL'} zexall: {passed} tests OK")
            fail += not ok
    except fetch.Skip as e:
        fetch.skipped("the test ROMs", e)
    return 1 if fail else 0


if __name__ == "__main__":
    sys.exit(main())
