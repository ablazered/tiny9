#!/bin/sh
# Host tests of the audio path, of the upload (main/upload.c, datacart.c), of the buttons (GPIO and the MCP23017 expander), of the flash slot store (main/slots.c), of the cartridge directory reader (main/cartdir.c) and of the cart image writer (carts.py): no board, no IDF.
set -eu
cd "$(dirname "$0")"
CC="${CC:-cc}"
command -v "$CC" > /dev/null || CC="${PY:-$PWD/../../.venv/bin/python} -m ziglang cc"
mkdir -p test/build
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror test/test_slots.c main/slots.c -o test/build/test_slots
./test/build/test_slots
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror test/test_uvol.c main/uvol.c main/slots.c -o test/build/test_uvol
./test/build/test_uvol
python3 -c "import sys; open(sys.argv[1], 'wb').write(bytes(i * 7 & 255 for i in range(5000)))" test/build/uv-a.bin && printf x > test/build/uv-b.bin
python3 uvol.py --size $((24 * 4096)) -o test/build/uv.img --image a.t9=test/build/uv-a.bin b=test/build/uv-b.bin > /dev/null
./test/build/test_uvol test/build/uv.img
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror test/test_cartdir.c main/cartdir.c main/slots.c -o test/build/test_cartdir
./test/build/test_cartdir
python3 ../../boards/tools/board_gen.py --boards ../../boards/tools/tests/boards --out test/build/gen 2> /dev/null
$CC -std=gnu11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -DTC_SAVE_FLUSH_MS=250 -Itest/fake_tasks -Itest/fake -Imain -I../../engine/core -Itest/build/gen/fx-expander -include test/build/gen/fx-expander/t9_board.h test/test_saves.c main/slots.c -o test/build/test_saves
./test/build/test_saves
for b in fx-expander fx-two-panels; do
    $CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Itest/fake -Imain -I../bringup/main -I../../engine/core -Itest/build/gen/$b -include test/build/gen/$b/t9_board.h test/test_buttons.c main/buttons.c main/mcp23017.c -o test/build/test_buttons_$b
    ./test/build/test_buttons_$b
done
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Imain test/test_power.c main/tca9554.c main/axp2101.c main/mcp23017.c -o test/build/test_power
./test/build/test_power
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -I../../engine/core -Imain test/test_upload.c main/upload.c main/datacart.c ../../engine/core/cart.c ../../engine/core/crc32.c ../../engine/core/inflate.c -o test/build/test_upload
./test/build/test_upload
$CC -std=gnu11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -DT9_SD=1 -Itest/fake -Imain -I../../engine/core -Itest/build/gen/fx-expander -include test/build/gen/fx-expander/t9_board.h test/test_user_store.c main/user_store.c main/uvol.c main/slots.c main/datacart.c main/upload.c ../../engine/core/cart.c ../../engine/core/crc32.c ../../engine/core/inflate.c -o test/build/test_user_store
./test/build/test_user_store
python3 ../../engine/tools/pack.py --type data --target gameboy --name "Tetris (World)" --file-ext gb --no-compress test/build/dc-file.bin test/build/dc-pack.t9 > /dev/null
cmp test/build/dc-ours.t9 test/build/dc-pack.t9
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Itest/fake -Imain -I../../engine/core -Itest/build/gen/fx-expander -include test/build/gen/fx-expander/t9_board.h test/test_t9mem.c -o test/build/test_t9mem
./test/build/test_t9mem
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Imain test/test_audio.c main/audio_conv.c main/es8311.c -o test/build/test_audio
./test/build/test_audio
mkdir -p test/build/wrap
python3 gen_audio_wrap.py test/build/wrap audio.h
cmp test/build/wrap/audio_wrap.c main/audio_wrap.c
cmp test/build/wrap/audio_wrap.cmake main/audio_wrap.cmake
mkdir -p test/build/exp
printf 'function _init() end function _update() end function _draw() end\n' > test/build/exp/prog.lua
mkdir -p test/build/exp/blobs
python3 -c "import sys; sys.stdout.buffer.write(bytes(range(256)) * 40)" > test/build/exp/blobs/a.bin
python3 -c "import sys; sys.stdout.buffer.write(b'hello' * 3000)" > test/build/exp/blobs/b.bin
python3 ../../engine/tools/pack.py --type lua --id progx --name "Prog X" test/build/exp/prog.lua test/build/exp/prog.t9 > /dev/null
python3 ../../engine/tools/pack.py --type data --target progx --name "Blobs" --blob-dir test/build/exp/blobs test/build/exp/data.t9 > /dev/null
python3 carts.py --offset 0x560000 --size 0x500000 --image-only test/build/exp/carts.img progx=test/build/exp/prog.t9 progx-data=test/build/exp/data.t9 > /dev/null
$CC -std=gnu11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Itest/fake -Imain -I../../engine/core -Itest/build/gen/fx-expander -include test/build/gen/fx-expander/t9_board.h test/test_expand_flash.c main/store_flash.c main/cartdir.c main/slots.c ../../engine/core/expand.c ../../engine/core/cart.c ../../engine/core/crc32.c ../../engine/core/inflate.c -o test/build/test_expand_flash
./test/build/test_expand_flash test/build/exp/carts.img progx a.bin 2
# expand.c must be linked: otherwise the weak tc_expand_* in lua_blob.c satisfy the references.
for f in launch lua_blob expand; do $CC -std=c11 -I../../engine/core -I../../engine/third_party/lua -DLUA_32BITS=1 -c ../../engine/core/$f.c -o test/build/exp/lk_$f.o; done
nm -g --defined-only test/build/exp/lk_expand.o | awk '{print $3}' | LC_ALL=C sort > test/build/exp/lk_expand.def
nm -g --defined-only test/build/exp/lk_lua_blob.o | awk '{print $3}' | LC_ALL=C sort > test/build/exp/lk_lua_blob.def
nm -u test/build/exp/lk_launch.o | awk '{print $2}' | LC_ALL=C sort > test/build/exp/lk_launch.und
LC_ALL=C comm -23 test/build/exp/lk_expand.def test/build/exp/lk_lua_blob.def | LC_ALL=C comm -12 - test/build/exp/lk_launch.und | grep -q . || { echo "launch.c needs nothing that only expand.c defines: a firmware image would not contain expand.c"; exit 1; }
python3 test/test_carts.py
