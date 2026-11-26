#!/bin/sh
# Amiga build: clean upstream copy (git HEAD) + patches/ -> build/amiga/stratagus (stripped)
# and build/amiga/stratagus.debug (symbols); the compiler output is in build/amiga/build.log.
# Usage: sh tools/build_amiga.sh [clean] [extra cmake -D options...]
# Needs the PC reference build first (build/pc-ref/stratagus: tolua.cpp, version-generated.h).
# The build tree lives in the Docker volume amiwargus-build.
# Nothing may be mounted at /tools in this image (the compiler disappears).
set -e
cd "$(dirname "$0")/.."
ROOT=$(pwd -W 2>/dev/null || pwd)
IMG=amigadev/crosstools:m68k-amigaos-gcc10
VOL=amiwargus-build
if [ "$1" = clean ]; then
  docker volume rm -f $VOL >/dev/null
  shift
fi
EXTRA="$*"
# -mtune=68060: no 64-bit MULS.L/DIVS.L (the 68060 traps them); -fno-threadsafe-statics: no threads
CFLAGS68K="-O2 -m68040 -mtune=68060 -mhard-float -fomit-frame-pointer -mcrt=nix20 -w"
CXXFLAGS68K="$CFLAGS68K -fno-threadsafe-statics"
mkdir -p build/amiga
MSYS_NO_PATHCONV=1 docker run --rm \
  -v "$ROOT/upstream/stratagus:/upstream:ro" -v "$ROOT/patches:/patches:ro" \
  -v "$ROOT/port/amiga:/port:ro" -v "$ROOT/tools:/amiw-tools:ro" \
  -v "$ROOT/build/pc-ref/stratagus:/gen:ro" -v $VOL:/work -v "$ROOT/build/amiga:/out" \
  -e EXTRA="$EXTRA" -e CFLAGS68K="$CFLAGS68K" -e CXXFLAGS68K="$CXXFLAGS68K" \
  $IMG sh /amiw-tools/build_amiga_inner.sh
