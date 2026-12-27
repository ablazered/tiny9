#!/usr/bin/env python3
"""Build the preset deflate dictionary from the corpus (corpus.py). Stdlib only.
  train.py tune            compare segment and gram lengths on held-out repositories
  train.py sources         write SOURCES.md from the corpus (repository, license, commit, files used)
  train.py build SIZE...   build dictionaries of SIZE bytes (4096 8192 16384 32768) from the whole corpus -> lua-dict-SIZE.bin
Method (COVER-like): greedily pick the most valuable windows. The best windows are written last, nearest to the data (shorter deflate distances)."""
import heapq, os, sys, zlib
from collections import Counter

import corpus

K, D = 256, 24


def grams_of(b, d):
    return [b[i:i + d] for i in range(len(b) - d + 1)]


def train(files, size, k=K, d=D):
    df = Counter()
    for b in files:
        df.update(set(grams_of(b, d)))
    val = {g: n - 1 for g, n in df.items() if n > 1}
    covered = set()

    def score(b, o, e):
        return sum(val.get(g, 0) for g in set(grams_of(b[o:e], d)) - covered)

    heap = []
    for fi, b in enumerate(files):
        o = 0
        while o < len(b):
            e = b.find(b"\n", min(o + k, len(b) - 1)) + 1 or len(b)
            heap.append((-score(b, o, e), fi, o, e))
            o = b.find(b"\n", o) + 1 or len(b)
    heapq.heapify(heap)
    picked, used = [], 0
    while heap and used < size:
        neg, fi, o, e = heapq.heappop(heap)
        now = score(files[fi], o, e)
        if now <= 0:
            continue
        if heap and now < -heap[0][0]:
            heapq.heappush(heap, (-now, fi, o, e))
            continue
        seg = files[fi][o:e]
        if used + len(seg) > size:
            seg = seg[:size - used]
        picked.append(seg)
        used += len(seg)
        covered.update(grams_of(files[fi][o:e], d))
    return b"".join(reversed(picked))


def deflate(b, zdict=b""):
    co = zlib.compressobj(9, zlib.DEFLATED, -15, 9, zlib.Z_DEFAULT_STRATEGY, zdict) if zdict else zlib.compressobj(9, zlib.DEFLATED, -15)
    return len(co.compress(b) + co.flush())


def total(files, zdict=b""):
    return sum(min(deflate(b, zdict), len(b)) for b in files)


def split(items):
    repos = sorted({r for r, _, _ in items})
    held = {r for i, r in enumerate(repos) if i % 5 == 4}
    return [b for r, _, b in items if r not in held], [b for r, _, b in items if r in held]


def write_sources(items):
    """Write SOURCES.md: each training repository of the dictionary, its license and commit, and the amount used."""
    import json
    repos = {r["repo"]: r for r in json.load(open(os.path.join(corpus.CORPUS_DIR, "repos.json")))}
    used = {}
    for r, _, b in items:
        n, sz = used.get(r, (0, 0))
        used[r] = (n + 1, sz + len(b))
    rows = [f"| [{r}]({repos[r]['url']}) | {repos[r]['license']} | `{repos[r]['commit'][:12]}` | {n} | {sz} |" for r, (n, sz) in sorted(used.items(), key=lambda x: x[0].lower())]
    head = (f"""# Источники словаря Lua (v1)

Словарь обучен только на чужом открытом коде: {len(used)} репозиториев GitHub, {len(items)} файлов, {sum(s for _, s in used.values())} байт Lua (файлы `.lua` и раздел `__lua__` картриджей PICO-8 `.p8`).
Ни одного файла этого проекта, ни одного ответа модели: `corpus.py` читает только клоны из этого списка и отбрасывает файл, совпадающий байт в байт с любым `.lua` / `.p8` дерева проекта.
Лицензии разрешающие (MIT, Apache-2.0, BSD-2/3-Clause, Zlib, Unlicense, CC0-1.0, ISC, 0BSD); список отбирает `fetch.py` по полю лицензии GitHub (`spdx_id`), текст лицензии в клонах не перечитывался.
Из словаря в картридж попадают куски строк (не файлы), их происхождение не отслеживается; перечень ниже служит указанием авторов и лицензий. Корпус воспроизводится: `fetch.py` клонирует, `train.py build` строит словарь.
Лимиты отбора: файл 300..60000 байт, средняя длина строки ≤ 120, не больше 150000 байт с репозитория.

| Репозиторий | Лицензия | Коммит | Файлов | Байт |
|---|---|---|---|---|
""")
    open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "SOURCES.md"), "w", encoding="utf-8").write(head + "\n".join(rows) + "\n")
    print("wrote SOURCES.md:", len(used), "repositories")


def main():
    items = corpus.load()
    if sys.argv[1:2] == ["tune"]:
        tr, va = split(items)
        sets = {"all": va, "small": [b for b in va if len(b) <= 8000], "p8-style": [b for b in va if b"_update" in b or b"_draw" in b]}
        base = {k: total(v) for k, v in sets.items()}
        print(f"train {len(tr)} files {sum(map(len, tr))} B; held out " + ", ".join(f"{k} {len(v)} files {base[k]} B" for k, v in sets.items()), flush=True)
        for size in (16384,):
            for k in (256, 512):
                for d in (12, 16, 24):
                    z = train(tr, size, k, d)
                    print(f"size {size:5d} k {k:4d} d {d:2d}: " + "  ".join(f"{n} {100 * (1 - total(v, z) / base[n]):4.1f} %" for n, v in sets.items()), flush=True)
    elif sys.argv[1:2] == ["build"]:
        files = [b for _, _, b in items]
        print(f"corpus: {len(files)} files, {sum(map(len, files))} B, {len({r for r, _, _ in items})} repositories")
        for s in sys.argv[2:]:
            open(f"lua-dict-{int(s)}.bin", "wb").write(train(files, int(s)))
            print("wrote", f"lua-dict-{int(s)}.bin")
    elif sys.argv[1:2] == ["sources"]:
        write_sources(items)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
