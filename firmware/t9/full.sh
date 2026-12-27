#!/bin/sh
# full.sh BOARD [BOARDS_DIR] - the whole flash of a board in one file, build/<BOARD>/<BOARD>-full.bin, for `esptool write-flash 0x0 FILE` or the browser flasher (esptool-js at address 0):
# bootloader, partition table, an empty otadata (the engine image boots), the engine image, the receiver image (a board with T9_RECEIVER), the carts partition with the carts of builtin.txt (read-only on the
# device) and, on a board with a user volume, that volume with every other cart of the list (uvol.py: the user can delete them), or with the carts of BOARDS_DIR/BOARD.carts when the board has such a list. A cart that needs a bigger display than the board has is left out, and so are the carts of separate.txt, which the user installs from their files; saves, settings and hib are 0xFF, so the board starts from an empty state.
# The two partition images stay in build/<BOARD>/ (carts.img, user.img), and `./t9 flash` writes them too. Needs `sh build.sh BOARD` and `web/build.sh` first: the carts are the ones in
# engine/build/device-carts.list (the page's carts, with machine code where web/build.sh could add it). esptool: T9_ESPTOOL, else esptool, esptool.py or `python3 -m esptool`.
set -eu
cd "$(dirname "$0")"
B="${1:?board id}"
BD=$(cd "${2:-../../boards}" && pwd)
IMG=build/$B
for f in bootloader/bootloader.bin partition_table/partition-table.bin t9.bin; do [ -f "$IMG/$f" ] || { echo "full.sh: no $IMG/$f: run sh build.sh $B first"; exit 1; }; done
LIST=../../engine/build/device-carts.list
[ -f "$LIST" ] || { echo "full.sh: no $LIST: run web/build.sh first"; exit 1; }
T=$(sed -n 's/^CONFIG_IDF_TARGET="\(.*\)"/\1/p' "$BD/generated/$B/sdkconfig.board")
MB=$(sed -n 's/^CONFIG_ESPTOOLPY_FLASHSIZE_\([0-9]*\)MB=y/\1/p' "$BD/generated/$B/sdkconfig.board")
case "$T" in esp32) BOOT=0x1000;; *) BOOT=0x0;; esac
TOOL=${T9_ESPTOOL:-}
if [ -z "$TOOL" ]; then
    for c in esptool esptool.py; do command -v "$c" > /dev/null 2>&1 && { TOOL=$c; break; }; done
    [ -n "$TOOL" ] || TOOL="python3 -m esptool"
fi
TABLE=$IMG/partition_table/partition-table.bin
part() { python3 -c 'import sys; sys.path.insert(0, "."); import carts; p = carts.partition_of(sys.argv[1], sys.argv[2]); print(hex(p[0]), hex(p[1]))' "$TABLE" "$1" 2> /dev/null; }
HAS_USER=$(part user > /dev/null && echo 1 || echo 0)
set -- $(part carts); CARTS_OFF=$1; CARTS_SIZE=$2
if [ "$HAS_USER" = 1 ]; then set -- $(part user); USER_OFF=$1; USER_SIZE=$2; fi
SETS=$(python3 - "$LIST" "$HAS_USER" "$CARTS_SIZE" "${USER_SIZE:-0}" "$BD/$B.carts" "$BD/generated/$B/t9_board.h" << 'EOF'
import os
import re
import sys
sys.path[:0] = [".", "../../engine/tools"]
import carts
import pack
import uvol
listed, has_user, carts_size, user_size, own, board = sys.argv[1], sys.argv[2] == "1", int(sys.argv[3], 0), int(sys.argv[4], 0), sys.argv[5], sys.argv[6]
files = dict(l.strip().split("=", 1) for l in open(listed) if l.strip())
size = lambda k: os.path.getsize("../../engine/" + files[k])
say = lambda s: print("full.sh:", s, file=sys.stderr)
head = {k: pack.parse(open("../../engine/" + f, "rb").read()) for k, f in files.items()}
program = {h["strings"][2]: k for k, h in head.items() if h["type"] != 3}      # the id of a program -> its key
screens = [(int(w), int(h)) for w, h in re.findall(r'^ +\{ (?:"[^"]*", ){5}(\d+), (\d+),', open(board).read(), re.M)]      # one for each panel the image can drive
if not screens:
    sys.exit(f"full.sh: no display in {board}")


def screen_why(k):
    """None when the cart can start on a display of this board (fits_needs of engine/core/launch.c), else the reason; the screen of a data cart is the one of its program"""
    h = head[k]
    if h["type"] == 3:
        k = program.get(h["strings"][1])
        return screen_why(k) if k else None
    w, rows = h["needs"][0][:2] if h["needs"] else (0, 0)
    rows += 12 if h["hints"] else 0                      # the hint zone, TC_HINTS_ZONE_H
    if any(w <= sw and rows <= sh for sw, sh in screens):
        return None
    return f"{k} needs a display of {w}x{rows}, this board has " + ", ".join(f"{sw}x{sh}" for sw, sh in screens)


def on_screen(keys):
    out = []
    for k in keys:
        why = screen_why(k)
        if why:
            say(f"left out: {k}: {why}")
        else:
            out.append(k)
    return out


apart = dict(l.strip().split(None, 1) for l in open("separate.txt") if l.strip() and l[0] != "#")      # KEY REASON: in no full image, their files are in engine/build/shelves
for k in apart:
    if k in files:
        say(f"separate file: {k} ({size(k) // 1024} KB): {apart[k]}")
for k, h in head.items():
    owner = program.get(h["strings"][1]) if h["type"] == 3 else None
    if k not in apart and owner in apart:
        sys.exit(f"full.sh: {k} is data of {owner}, which separate.txt leaves out: list it there too")
files = {k: f for k, f in files.items() if k not in apart}
lines = [l.split("#")[0].split() for l in open(own)] if os.path.exists(own) else []
if not has_user:                                         # a board without a user volume keeps every cart in the carts partition
    builtin, user = on_screen(files), []
else:
    builtin = [k for k in (l.strip() for l in open("builtin.txt")) if k in files]
    builtin += [l[1] for l in lines if l and l[0] == "builtin" and l[1] in files]
    listed_builtin = set(builtin)
    builtin = on_screen(builtin)
    while builtin and carts.DIR_BYTES + sum(-(-size(k) // 4) * 4 for k in builtin) > carts_size:      # from the end
        say(f"not in the carts partition: {builtin[-1]} ({size(builtin[-1])} bytes): it has {carts_size} bytes")
        listed_builtin.discard(builtin.pop())            # it goes to the user volume instead
    if not lines:
        user = on_screen(k for k in files if k not in listed_builtin)
    else:                                                # the board has a list of its own: these, in this order, while they fit
        user, reserve = [], 0
        used = uvol.SECTOR                               # the record .image
        for line in lines:
            if not line or line[0] == "builtin":
                continue
            if line[0] == "reserve":
                reserve = int(line[1]) * 1024
                continue
            key = line[0]
            if key in apart:
                sys.exit(f"full.sh: {key} is in {os.path.basename(own)} and in separate.txt")
            if key not in files:
                say(f"left out: {key}: not in this build")
                continue
            if not on_screen([key]):
                continue
            target = program.get(head[key]["strings"][1]) if head[key]["type"] == 3 else None
            if target and target not in builtin + user:
                say(f"left out: {key}: its program {target} is not in the image")
                continue
            n = -(-(uvol.HDR + size(key)) // uvol.SECTOR) * uvol.SECTOR
            if used + n > user_size - reserve:
                say(f"left out: {key}: {n // 1024} KB, {(user_size - reserve - used) // 1024} KB are left")
                continue
            used += n
            user.append(key)
            say(f"in the user volume: {key} ({n // 1024} KB)")
        say(f"built in: {' '.join(builtin)}")
    used = uvol.SECTOR + sum(-(-(uvol.HDR + size(k)) // uvol.SECTOR) * uvol.SECTOR for k in user)
    say(f"user volume: {len(user)} carts, {used // 1024} of {user_size // 1024} KB, free {(user_size - used) // 1024} KB")
used = carts.DIR_BYTES + sum(-(-size(k) // 4) * 4 for k in builtin)
say(f"carts partition: {len(builtin)} carts, {used // 1024} of {carts_size // 1024} KB, free {(carts_size - used) // 1024} KB")
for k in builtin:
    print(f"carts {k}={files[k]}")
for k in user:
    print(f"user {k}.t9=../../engine/{files[k]}")
EOF
)
CARTS=$(echo "$SETS" | sed -n 's/^carts //p' | tr '\n' ' '); USERS=$(echo "$SETS" | sed -n 's/^user //p' | tr '\n' ' ')
if grep -q '^CONFIG_SPIRAM=y' "$BD/generated/$B/sdkconfig.board"; then     # Boards with PSRAM run cart programs as machine code, because the wasm3 interpreter is too slow for them.
    ( cd ../../engine && python3 -c '
import sys
sys.path.insert(0, "tools")
import pack
carts = [(kv.split("=", 1)[0], pack.parse(open(kv.split("=", 1)[1], "rb").read())) for kv in sys.argv[1:]]
bare = [k for k, h in carts if h["type"] == 1 and not h["aots"]]
if bare: sys.exit("full.sh: WASM programs without machine code: " + ", ".join(bare) + ". Run ./t9 build where node and the ESP-IDF image are (engine/aot/README.md), then full.sh again")' $CARTS )
fi
( cd ../../engine && python3 ../firmware/t9/carts.py --offset "$CARTS_OFF" --size "$CARTS_SIZE" --image-only "../firmware/t9/$IMG/carts.img" $CARTS )
PARTS="$BOOT $IMG/bootloader/bootloader.bin 0x8000 $TABLE 0x10000 $IMG/t9.bin $CARTS_OFF $IMG/carts.img"
if [ "$HAS_USER" = 1 ]; then
    python3 uvol.py --size "$USER_SIZE" -o "$IMG/user.img" --image $USERS
    PARTS="$PARTS $USER_OFF $IMG/user.img"
fi
if grep -q '^#define T9_RECEIVER ' "$BD/generated/$B/t9_board.h"; then
    [ -f "build/$B-rx/t9.bin" ] || { echo "full.sh: no build/$B-rx/t9.bin: run sh build.sh $B first"; exit 1; }
    python3 -c 'import sys; open(sys.argv[1], "wb").write(b"\xff" * 0x2000)' "$IMG/otadata-blank.bin"
    set -- $(part rx); RX_OFF=$1
    set -- $(part otadata); OTA_OFF=$1
    PARTS="$PARTS $OTA_OFF $IMG/otadata-blank.bin $RX_OFF build/$B-rx/t9.bin"
fi
OUT=$IMG/$B-full.bin
$TOOL --chip "$T" merge_bin -o "$OUT" --flash_mode keep --flash_freq keep --flash_size keep --fill-flash-size "${MB}MB" $PARTS
echo "full.sh: $OUT $(wc -c < "$OUT") bytes, sha256 $(sha256sum "$OUT" | cut -c1-64)"
