"""Encoder output for the C receiver test.
Usage: gen_modem_e2e.py CART OUTDIR
Needs numpy and reedsolo, and MODEM_REF set to the directory of the reference modem.
Writes OUTDIR/e2e_cart.bin, e2e_F.bin and e2e_A.bin for profiles F (parity 64) and A (parity 32).
Format: u8 pc, then per segment 3 header bytes followed by the segment's groups in demodulator output order:
symbol after symbol, bsym bytes each (interleaved and whitened)."""
import os, pathlib, sys

REF = pathlib.Path(os.environ["MODEM_REF"])
sys.path.insert(0, str(REF))
import numpy as np
from coding import encode_packets
from phy import F, A, GROUP, hdr_word, n_groups, slot_map, whiten

NP = {0: 8, 1: 6}
SID = 0x5A17


def segment_bytes(p, pc, packets, segno):
    ng = n_groups(p, pc, len(packets))
    stream = np.frombuffer(b"".join(packets), np.uint8)
    stream = np.concatenate([stream, np.zeros(ng * p.gbytes - len(stream), np.uint8)]) ^ whiten(ng * p.gbytes)
    out = bytearray(hdr_word(p, pc, len(packets), segno))
    for g in range(ng):
        slots = np.zeros(p.gbytes, np.uint8)
        slots[slot_map(p)] = stream[g * p.gbytes:(g + 1) * p.gbytes]
        out += slots.reshape(p.bsym, GROUP).T.reshape(-1).tobytes()
    return bytes(out)


def main(cart_path, outdir):
    out = pathlib.Path(outdir)
    out.mkdir(parents=True, exist_ok=True)
    cart = pathlib.Path(cart_path).read_bytes()
    (out / "e2e_cart.bin").write_bytes(cart)
    for p, parity in ((F, 64), (A, 32)):
        pc = parity // 16 - 1
        pk = encode_packets(cart, SID, parity, 0.5)
        data = bytes([pc]) + b"".join(segment_bytes(p, pc, pk[i:i + NP[p.pid]], (i // NP[p.pid]) & 255)
                                       for i in range(0, len(pk), NP[p.pid]))
        (out / f"e2e_{p.name}.bin").write_bytes(data)


main(*sys.argv[1:3])
