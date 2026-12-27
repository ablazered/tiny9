import sys
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parents[1] / "tools"), str(Path(__file__).resolve().parents[3] / "engine" / "tools")]
from pd_ops import floor_assign  # noqa: E402

CASES = [
    ("x //= y", "x = x // (y)"),
    ("  self.f //= 2 -- c", "  self.f = self.f // (2) -- c"),
    ("a.b[c.d] //= 1", "a.b[c.d] = a.b[c.d] // (1)"),
    ("t[i + 1] //= 3", "t[i + 1] = t[i + 1] // (3)"),
    ("obj:m().v //= 2", "obj:m().v = obj:m().v // (2)"),
    ("if c then x //= 3 end", "if c then x = x // (3) end"),
    ("x //= y; z //= 1", "x = x // (y); z = z // (1)"),
    ('x //= f("a--b")', 'x = x // (f("a--b"))'),
    ("x //= a +\n  b\ny = 1", "x = x // (a +\n  b)\ny = 1"),
    ("x //= f(a,\n  b)\ny = 1", "x = x // (f(a,\n  b))\ny = 1"),
    ("x //= 2\ny //= 3", "x = x // (2)\ny = y // (3)"),
    ('s = "a //= b" -- x //= 1', 's = "a //= b" -- x //= 1'),
    ("x = a // b", "x = a // b"),
    ("x <<= 1", "x <<= 1"),
]
bad = 0
for src, want in CASES:
    got = floor_assign(src)
    if got != want:
        bad += 1
        print("FAIL %r\n  got  %r\n  want %r" % (src, got, want))
print("pd_ops: %s" % ("FAILED %d" % bad if bad else "ok (%d cases)" % len(CASES)))
sys.exit(1 if bad else 0)
