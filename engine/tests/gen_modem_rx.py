"""Generate the signals for the C receiver test.

Usage: gen_modem_rx.py CART OUTDIR
Requires the Python packages numpy, scipy and reedsolo.

Output files:
OUTDIR/rx/NAME.s16    16 kHz mono int16 LE signal
OUTDIR/rx/NAME48.s16  48 kHz signal, only for some channels
OUTDIR/rx/NAME.cart   transmitted bytes
OUTDIR/rx/NAME.trace  result of the Python reference decoder: one line `pos pc np segno mask_hex` per demodulated segment, then `done 0|1`"""
import os, pathlib, sys

REF = pathlib.Path(os.environ["MODEM_REF"])
sys.path.insert(0, str(REF))
import numpy as np
from scipy import signal
import channel2
from channel2 import Cond, apply
from encode import make_signal16, to_48k
from decode import Decoder
from rx import demod_segment, read_header
from coding import pkt_unpack, data_len, RlncDecoder, check_object
import importlib.util
_spec = importlib.util.spec_from_file_location("ref_run", REF / "run.py")
_run = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_run)
sample_cond = _run.sample_cond


class Capture:
    last48 = None

    def __getattr__(self, name):
        return getattr(signal, name)

    def resample_poly(self, y, up, down):
        if (up, down) == (1, 3):
            Capture.last48 = np.asarray(y).copy()
        return signal.resample_poly(y, up, down)


channel2.signal = Capture()


class TraceDecoder(Decoder):
    def __init__(self):
        super().__init__()
        self.trace = []

    def _segment(self, p, pos, pc, npk, h0):
        par = 16 * (pc + 1)
        mask = 0
        before = self.cart
        for i, (cw, rel) in enumerate(demod_segment(p, self.buf, pos, pc, npk, h0)):
            r = pkt_unpack(cw, par)
            if r is None:
                for ne in (par // 2, par - 4):
                    r = pkt_unpack(cw, par, sorted(int(j) for j in np.argsort(rel)[:ne]))
                    if r is not None:
                        break
            if r is None:
                continue
            sid, k, idx, length, data = r
            if k != -(-length // data_len(par)):
                continue
            dec = self.rl.setdefault(sid, RlncDecoder(sid, k, length, data_len(par)))
            if dec.k != k or dec.length != length:
                continue
            self.cur = sid
            mask |= 1 << i
            dec.add(idx, data)
            if dec.rank == k:
                self.cart = check_object(dec.object())
                if self.cart is not None:
                    break
        self.trace.append((self.base + pos, pc, npk, read_header(p, self.buf, pos)[2], mask))
        if self.cart is None:
            self.segs_ok += 1 if mask else 0
            self.segs_bad += 0 if mask else 1


def write_case(out, name, x16, cart, x48=None, peak=0.7):
    s = peak * 32767 / np.abs(x16).max()
    q16 = np.round(x16 * s).astype("<i2")
    (out / f"{name}.s16").write_bytes(q16.tobytes())
    (out / f"{name}.cart").write_bytes(cart)
    if x48 is not None:
        (out / f"{name}48.s16").write_bytes(np.round(x48 * s).astype("<i2").tobytes())
    d = TraceDecoder()
    x = q16.astype(float) / 32768
    for i in range(0, len(x), 8000):
        if d.feed(x[i:i + 8000])["done"]:
            break
    else:
        d.feed(np.zeros(0), final=True)
    lines = [f"{p} {pc} {npk} {sn} {m:x}" for p, pc, npk, sn, m in d.trace] + [f"done {int(d.cart is not None)}"]
    (out / f"{name}.trace").write_text("\n".join(lines) + "\n")
    print(f"{name}: {len(x16) / 16000:.1f} s, python done={d.cart is not None}, {len(d.trace)} segments", flush=True)


def main(cart_path, outdir):
    out = pathlib.Path(outdir) / "rx"
    out.mkdir(parents=True, exist_ok=True)
    cart = pathlib.Path(cart_path).read_bytes()
    rng0 = np.random.default_rng(42)
    small = rng0.integers(0, 256, 6000, dtype=np.uint8).tobytes()
    seeds_cart = rng0.integers(0, 256, 5000, dtype=np.uint8).tobytes()

    x16, _ = make_signal16(cart, "F", 64, 0.3, sid=0x5A17)
    write_case(out, "F_clean", x16, cart, to_48k(x16))

    exact = small[:1984]                    # One segment without spare packets. The file ends with the last packet, where a browser trims the decoded file.
    x16, _ = make_signal16(exact, "F", 64, 0.3, sid=0x1984)
    write_case(out, "F_exact", x16, exact, to_48k(x16))

    x16, _ = make_signal16(small, "F", 64, 0.6, sid=0x1111)
    y = apply(to_48k(x16), Cond(opus_kbps=64, late_s=3.0, dropout_s=0.5), np.random.default_rng(3))
    write_case(out, "F_opus", y, small)

    x16, _ = make_signal16(small, "A", 32, 1.5, sid=0x2222)
    y = apply(to_48k(x16), Cond(opus_kbps=64, rt60=0.3, band=(500, 7000), snr_db=20.0, ppm=150.0), np.random.default_rng(4))
    write_case(out, "A_room", y, small, Capture.last48[:len(y) * 3])

    for profile in "FA":
        par = 64 if profile == "F" else 32
        x16, _ = make_signal16(seeds_cart, profile, par, 0.5, sid=0x3000 + ord(profile))
        x48 = to_48k(x16)
        for seed in range(1, 6):
            rng = np.random.default_rng(1000 * seed + 7)
            c = sample_cond(profile, rng)
            write_case(out, f"{profile}_seed{seed}", apply(x48, c, rng), seeds_cart)


main(*sys.argv[1:3])
