#!/bin/sh
# Builds the reference renderer build/ref_render from libopenmpt (downloaded into build/music-venv, project-local; nothing is installed).
set -eu
cd "$(dirname "$0")/../.."
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-$PWD/../.venv/bin/python}"
V=build/music-venv
L=$V/libopenmpt-0.8.9+release
if [ ! -f $L/bin/libopenmpt.a ]; then
    mkdir -p $V
    curl -sL -o $V/lo.tgz "https://lib.openmpt.org/files/libopenmpt/src/libopenmpt-0.8.9+release.makefile.tar.gz"
    tar xzf $V/lo.tgz -C $V
    for t in cc:cc cxx:c++ ar:ar; do printf '#!/bin/sh\nexec %s -W ignore -m ziglang %s "$@"\n' "$PY" "${t#*:}" > $V/z${t%%:*}; chmod +x $V/z${t%%:*}; done
    (cd $L && make -j4 CC="$PWD/../zcc" CXX="$PWD/../zcxx" LD="$PWD/../zcxx" AR="$PWD/../zar" NO_ZLIB=1 NO_MPG123=1 NO_OGG=1 NO_VORBIS=1 NO_VORBISFILE=1 \
        NO_SDL2=1 NO_PORTAUDIO=1 NO_PULSEAUDIO=1 NO_SNDFILE=1 NO_FLAC=1 EXAMPLES=0 TEST=0 OPENMPT123=0 SHARED_LIB=0 STATIC_LIB=1 bin/libopenmpt.a)
fi
"$PY" -m ziglang c++ -O2 -x c -I$L tests/music/ref_render.c -x none $L/bin/libopenmpt.a -o build/ref_render
echo "build/ref_render ready"
