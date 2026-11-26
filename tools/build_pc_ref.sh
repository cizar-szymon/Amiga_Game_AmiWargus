#!/bin/sh
# PC reference: clean upstream Stratagus + Wargus (wartool), MSYS2 UCRT64.
# Run:  C:/msys64/usr/bin/env MSYSTEM=UCRT64 C:/msys64/usr/bin/bash -lc "sh <repo>/tools/build_pc_ref.sh"
# Then: tools/make_empty_war.py for missing archives, wartool, copy Wargus scripts (docs/PORTING.md).
set -e
R=$(cd "$(dirname "$0")/.." && pwd -W 2>/dev/null || pwd)
cd "$R"
B=build/pc-ref/stratagus
cmake -S upstream/stratagus -B $B -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_VENDORED_LUA=ON -DBUILD_VENDORED_SDL=ON -DBUILD_VENDORED_MEDIA_LIBS=ON \
  -DWITH_THEORA=OFF -DWITH_OPENMP=OFF -DWITH_STACKTRACE=OFF -DENABLE_USEGAMEDIR=ON
# Ninja has no rules for the libraries of the external projects: build them first, in order.
# The first lua pass can lose a race for lua.h, so every target gets a second try.
for t in lua zlib png bzip2 ogg vorbis jpeg SDL2 SDL2_image SDL2_mixer; do
  cmake --build $B --target $t || cmake --build $B --target $t
done
# SDL2_image picks up WebP/AVIF/TIFF from MSYS2 but Stratagus does not link them.
I=$B/SDL2_image/src/SDL2_image-build
cmake -DSDL2IMAGE_AVIF=OFF -DSDL2IMAGE_TIF=OFF -DSDL2IMAGE_WEBP=OFF $I
cmake --build $I
cmake --build $B
cmake -S upstream/wargus -B build/pc-ref/wargus -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DENABLE_VENDORED_LIBS=OFF -DWITH_STORMLIB=OFF \
  "-DCMAKE_CXX_STANDARD_LIBRARIES=-lshlwapi -lole32 -lcomdlg32 -lshell32 -luuid -loleaut32" \
  "-DCMAKE_C_STANDARD_LIBRARIES=-lshlwapi -lole32 -lcomdlg32 -lshell32 -luuid -loleaut32" \
  -DSTRATAGUS=$R/$B/stratagus.exe -DSTRATAGUS_INCLUDE_DIR=$R/upstream/stratagus/gameheaders
cmake --build build/pc-ref/wargus
