#!/bin/sh
# Builds the native test tools into build/nes: the machine (objects cached in build/nes/nobj, compiled again when its source is newer), test_nes (the program layer on the engine core) and runner (the machine headless).
# Needs the fetched machine (not fetched: one line, nothing built).
set -eu
cd "$(dirname "$0")/../../engine"
P=../emulators/nes; B=build/nes; M=$B/src/peak
"${PY:-python3}" $P/tools/fetch_core.py --build $B
[ -f $B/notices.c ] || { echo "build_native.sh: the NES machine is not fetched" >&2; exit 0; }
mkdir -p $B/nobj
OBJS=
for f in $M/src/nes $M/src/nes_apu $M/src/nes_cpu $M/src/nes_ppu $M/src/nes_rom $M/src/nes_mapper $M/src/nes_state $(for m in $(cat $B/mappers.txt); do echo $M/src/nes_mapper/nes_mapper$m; done) $B/stubs; do
    f=${f%.c}; o=$B/nobj/$(basename "$f").o
    [ "$o" -nt "$f.c" ] || sh $P/cc.sh -std=gnu11 -O2 -w -I$P -I$M/inc -c "$f.c" -o "$o"
    OBJS="$OBJS $o"
done
echo "$OBJS" > $B/nobj/list
CORE="core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/audio.c"
F="-std=gnu11 -O2 -Wall -Wextra -Werror -Icore -I$P -I$M/inc"
sh $P/cc.sh $F -c $P/nes_core.c -o $B/nobj/nes_core.o
sh $P/cc.sh -std=gnu11 -O2 -w -I$P -I$M/inc -DNES_CPU_FORCE_SLOW -c $M/src/nes_cpu.c -o $B/nobj/nes_cpu_slow.o
sh $P/cc.sh -std=gnu11 -O2 -w -I$P -I$M/inc $P/diff_cpu.c $OBJS -o $B/diff_fast
sh $P/cc.sh -std=gnu11 -O2 -w -I$P -I$M/inc $P/diff_cpu.c $(echo "$OBJS" | sed "s|$B/nobj/nes_cpu.o|$B/nobj/nes_cpu_slow.o|") -o $B/diff_slow
sh $P/cc.sh $F $OBJS $B/nobj/nes_core.o $P/runner.c -o $B/runner
sh $P/cc.sh $F $OBJS $B/nobj/nes_core.o ../emulators/common/notes.c $P/nes_save.c $P/nes_screen.c $P/nes_sound.c $P/nes_prog.c $B/notices.c ../emulators/common/host_stubs.c $P/test_nes.c $CORE -lm -o $B/test_nes
