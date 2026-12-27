"""Builds the single-file page with the scripts, the engine wasm and the carts inlined."""
import base64
import hashlib
import json
import pathlib
import sys
import zlib

sys.path.insert(0, str(pathlib.Path(__file__).parent.parent / "engine" / "tools"))
import mkfont

PIECE = 96 << 10                                            # Bytes of a file in one script. The size is a multiple of 3, so every piece is whole base64.
NUMBER = 9                                                  # Width of a position in the page, padded with spaces. Filling in a position does not move any bytes.
web = pathlib.Path(__file__).parent
wasm_path, out_path, shell_path = map(pathlib.Path, sys.argv[1:4])
carts = {a.split("=", 1)[0]: pathlib.Path(a.split("=", 1)[1]) for a in sys.argv[4:]}

system = {k: carts.pop(k) for k in ("instruments",) if k in carts}    # The engine reads these files from the store, and the player does not see them (TC_STORE_INSTRUMENTS in core/store.h).


def raw_deflate(data):
    z = zlib.compressobj(9, zlib.DEFLATED, -15)
    return z.compress(data) + z.flush()


def parts(kind, key, data):
    return "".join(f'<script>TCBoot.part("{kind}","{key}",{len(data)},{at},"{base64.b64encode(data[at:at + PIECE]).decode("ascii")}");TCBoot.at(/*AT*/)</script>\n' for at in range(0, len(data), PIECE))


def boot_font():
    glyphs = mkfont.load_font("6x10")[2]
    return base64.b64encode(b"".join(bytes(glyphs[c]) for c in [*range(0x20, 0x7F), *range(0x410, 0x450), 0x401, 0x451])).decode("ascii")


page = (web / "host.html").read_text(encoding="utf-8")
for marker, text in (
    ("/*CSS*/", (web / "host.css").read_text(encoding="utf-8")),
    ("/*UTIL_JS*/", (web / "util.js").read_text(encoding="utf-8")),
    ("/*I18N_JS*/", (web / "i18n.js").read_text(encoding="utf-8")),
    ("/*RX_JS*/", (web / "rx.js").read_text(encoding="utf-8")),
    ("/*B32768_JS*/", (web / "b32768.js").read_text(encoding="utf-8")),
    ("/*PASTE_JS*/", (web / "paste.js").read_text(encoding="utf-8")),
    ("/*PANEL_JS*/", (web / "gamepanel.js").read_text(encoding="utf-8")),
    ("/*IDEAS*/", json.dumps(json.loads((web / "ideas.json").read_text(encoding="utf-8")), ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")),
    ("/*IDEAS_JS*/", (web / "ideas.js").read_text(encoding="utf-8")),
    ("/*CHECK_JS*/", (web / "check.js").read_text(encoding="utf-8")),
    ("/*NATIVE_JS*/", "".join((web / n).read_text(encoding="utf-8") for n in ("wasmfuel.js", "api_native.js", "wasmnative.js"))),
    ("/*DEBUG_JS*/", (web / "debug.js").read_text(encoding="utf-8")),
    ("/*IMAGE_JS*/", (web / "image.js").read_text(encoding="utf-8")),
    ("/*GAME_JS*/", (web / "mygame.js").read_text(encoding="utf-8")),
    ("/*HIB_JS*/", (web / "hib.js").read_text(encoding="utf-8")),
    ("/*BOOT_JS*/", (web / "boot.js").read_text(encoding="utf-8")),
    ("/*DEVICE_JS*/", (web / "device.js").read_text(encoding="utf-8")),
    ("/*SCALE_JS*/", (web / "scale.js").read_text(encoding="utf-8")),
    ("/*INPUT_JS*/", (web / "input.js").read_text(encoding="utf-8")),
    ("/*JS*/", (web / "host.js").read_text(encoding="utf-8")),
    ("/*FONT*/", boot_font()),
    ("/*PARTS*/", parts("engine", "wasm", raw_deflate(wasm_path.read_bytes())) + parts("engine", "launcher", shell_path.read_bytes())
     + "".join(parts(kind, k, f.read_bytes()) for kind, c in (("system", system), ("carts", carts)) for k, f in c.items())),
    ("/*CART_JS*/", (web / "dict_v1.js").read_text(encoding="utf-8") + (web / "cartfmt.js").read_text(encoding="utf-8")),
    ("/*CARTS_JS*/", (web / "carts.js").read_text(encoding="utf-8")),
):
    assert page.count(marker) == 1, marker
    page = page.replace(marker, text)
assert page.count("/*PAGE_ID*/") == page.count("/*TOTAL*/") == 1
page = page.replace("/*PAGE_ID*/", "0" * 64).replace("/*TOTAL*/", "/*T*/".ljust(NUMBER)).encode("utf-8")
head, *rest = page.split(b"/*AT*/")
size = len(page) + len(rest) * (NUMBER - len(b"/*AT*/"))
at, out = len(head), [head]
for piece in rest:
    out += [str(at).rjust(NUMBER).encode(), piece]
    at += NUMBER + len(piece)
page = b"".join(out).replace(b"/*T*/".ljust(NUMBER), str(size).rjust(NUMBER).encode())
assert len(page) == size == at
# A hibernation snapshot (web/hib.js) is bound to the page ID, so a different build does not restore old memory.
page = page.replace(b'TC_PAGE_ID = "' + b"0" * 64, b'TC_PAGE_ID = "' + hashlib.sha256(page).hexdigest().encode())
out_path.write_bytes(page)
