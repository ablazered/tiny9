"""Test signals for the page's Receive screen: a cart sent by the v2 audio modem.
Run with a Python that has numpy and the audio-modem reference:
  web/tests/make_modem_audio.py [OUTDIR=build/modem/web]
Needs the cover in build/covers/lua-example, made by web/build.sh."""
import pathlib
import subprocess
import sys

ENGINE = pathlib.Path(__file__).resolve().parents[2] / "engine"
V2 = ENGINE.parent / "audio-modem" / "v2"
sys.path.insert(0, str(V2))
import numpy as np
from scipy import signal
import channel2
from channel2 import Cond, apply
from encode import make_signal16, to_48k, write_wav


class Capture:
    """Wraps scipy.signal to capture the 48 kHz signal a microphone would deliver, before the last resample to 16 kHz."""
    last48 = None

    def __getattr__(self, name):
        return getattr(signal, name)

    def resample_poly(self, y, up, down):
        if (up, down) == (1, 3):
            Capture.last48 = np.asarray(y).copy()
        return signal.resample_poly(y, up, down)


channel2.signal = Capture()


def pack_small(path: pathlib.Path, work: pathlib.Path, size: int) -> None:
    """Pads with random text to exactly `size` packed bytes. Each added character grows the cart by 0 or 1 byte, so no size is skipped."""
    import random
    program = work / "rx1984.lua"

    def pack(pad: int) -> int:
        text = random.Random(1984).choices("0123456789abcdef", k=pad)
        program.write_text("function _draw() cls() print('rx 1984', 4, 4, 7) end\n-- " + "".join(text) + "\n")
        subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--type", "lua", "--id", "rx-1984", "--name", "Rx 1984", "--version", "3", str(program), str(path)], check=True, stdout=subprocess.DEVNULL)
        return path.stat().st_size

    lo, hi = 0, 2 * size * 2
    while lo < hi:
        mid = (lo + hi) // 2
        lo, hi = (mid + 1, hi) if pack(mid) < size else (lo, mid)
    assert pack(lo) == size, f"no cart of {size} bytes"
out = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ENGINE / "build/modem/web")
out.mkdir(parents=True, exist_ok=True)
cart = out / "brk-rx.t9"
subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--type", "lua", "--id", "lua-example", "--name", "Lua Example (приём)", "--version", "3",
                "--cover", str(ENGINE / "build/covers/lua-example/f120.png"), "--cover-method", "thresh",
                str(ENGINE / "../examples/lua-example/main.lua"), str(cart)], check=True, stdout=subprocess.DEVNULL)
subprocess.run([sys.executable, str(V2 / "encode.py"), str(cart), str(out / "brk-rx-F.ogg"), "--profile", "F", "--sid", "4242"], check=True)
small = out / "brk-rx-1984.t9"
pack_small(small, out, 1984)
subprocess.run([sys.executable, str(V2 / "encode.py"), str(small), str(out / "brk-rx-1984-F.ogg"), "--profile", "F", "--sid", "4244"], check=True)
x16, _ = make_signal16(cart.read_bytes(), "A", sid=4243)
apply(to_48k(x16), Cond(opus_kbps=64, rt60=0.3, band=(500, 7000), snr_db=20.0, ppm=150.0), np.random.default_rng(4))
write_wav(str(out / "brk-rx-A.wav"), np.clip(Capture.last48, -1, 1))
print("wrote", *sorted(p.name for p in out.iterdir()))
