import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from section import read_leb

PAGE = 65536


def parse(m):
    """Returns a dict: types [(params, results)], imports [(module, name, kind, desc)], exports {name: (kind, index)}, memory (initial, max or None, imported)."""
    info = {"types": [], "imports": [], "exports": {}, "memory": None, "start": False}
    p = 8
    while p < len(m):
        sid = m[p]
        size, q = read_leb(m, p + 1)
        end = q + size
        if sid == 1:
            n, q = read_leb(m, q)
            for _ in range(n):
                q += 1
                np, q = read_leb(m, q); params = list(m[q:q + np]); q += np
                nr, q = read_leb(m, q); res = list(m[q:q + nr]); q += nr
                info["types"].append((params, res))
        elif sid == 2:
            n, q = read_leb(m, q)
            for _ in range(n):
                l, q = read_leb(m, q); mod = m[q:q + l].decode(); q += l
                l, q = read_leb(m, q); name = m[q:q + l].decode(); q += l
                kind = m[q]; q += 1
                if kind == 0:
                    t, q = read_leb(m, q); desc = t
                elif kind == 2:
                    fl, q = read_leb(m, q); lo, q = read_leb(m, q); hi = None
                    if fl & 1: hi, q = read_leb(m, q)
                    desc = (lo, hi); info["memory"] = (lo, hi, True)
                else:
                    desc = None
                    info["unsupported"] = (mod, name, kind)
                info["imports"].append((mod, name, kind, desc))
        elif sid == 5:
            n, q = read_leb(m, q)
            fl, q = read_leb(m, q); lo, q = read_leb(m, q); hi = None
            if fl & 1: hi, q = read_leb(m, q)
            info["memory"] = (lo, hi, False)
        elif sid == 7:
            n, q = read_leb(m, q)
            for _ in range(n):
                l, q = read_leb(m, q); name = m[q:q + l].decode(); q += l
                kind = m[q]; idx, q = read_leb(m, q + 1)
                info["exports"][name] = (kind, idx)
        elif sid == 8:
            info["start"] = True
        p = end
    return info
