#!/bin/sh
# Runs inside the Docker image (started by tools/build_amiga.sh).
# /upstream = upstream/stratagus (read only), /patches, /port = port/amiga, /gen = PC reference build,
# /work = build volume, /out = build/amiga.
set -e

# upstream as committed (git HEAD, without local edits) + every patch; refreshed only when something changed
STAMP="$(cd /upstream && git -c safe.directory=/upstream rev-parse HEAD) $(cat /patches/*.patch | md5sum)"
if [ "$STAMP" != "$(cat /work/src.stamp 2>/dev/null)" ]; then
  rm -rf /work/src.new
  mkdir -p /work/src.new
  (cd /upstream && git -c safe.directory=/upstream archive HEAD) | (cd /work/src.new && tar xf -)
  mkdir -p /work/src.new/third-party
  # third-party is a git submodule: also taken as committed, so that patches apply to a clean tree
  (cd /upstream/third-party && git -c safe.directory='*' archive HEAD) | (cd /work/src.new/third-party && tar xf -)
  for p in /patches/*.patch; do
    (cd /work/src.new && patch -p1 -s < "$p") || { echo "patch failed: $p"; exit 1; }
  done
  # keep the time stamps of files that did not change, so that only they are recompiled
  mkdir -p /work/src
  (cd /work/src.new && find . -type f) | while read -r f; do
    if ! cmp -s "/work/src.new/$f" "/work/src/$f"; then
      mkdir -p "$(dirname "/work/src/$f")"
      cp "/work/src.new/$f" "/work/src/$f"
    fi
  done
  rm -rf /work/src.new
  echo "$STAMP" > /work/src.stamp
fi

# libstdc++ of this toolchain was built for a C library that differs from libnix in two symbols
# (tools/check_stdcxx_libc.sh lists them):
#   ___errno  called as a function "int *__errno(void)"; in libnix it is a variable -> crash on
#             every errno access inside libstdc++ (std::filesystem error paths and others);
#   __ctype_  used as the character class array itself; in libnix it is a pointer to the array ->
#             wrong isspace() etc. in every stream extraction (operator>> split words at random).
# Link a copy in which both undefined symbols are renamed to ours (port/amiga/src/amiga_start.c).
# In the same copy stat() and lstat() go through amiw_stat() / amiw_lstat(): for std::filesystem
# every failed stat means "no such file" (libnix reports other codes, e.g. for a path that runs
# through a file, and fs::exists() then throws instead of returning false).
STDCXX=$(m68k-amigaos-g++ $CXXFLAGS68K -print-file-name=libstdc++.a)
if [ ! -f /work/libamiwstdc++-3.a ] || [ "$STDCXX" -nt /work/libamiwstdc++-3.a ]; then
  m68k-amigaos-objcopy --redefine-sym ___errno=_amiw_errno_fn --redefine-sym __ctype_=_amiw_ctype_tab     --redefine-sym _stat=_amiw_stat --redefine-sym _lstat=_amiw_lstat     "$STDCXX" /work/libamiwstdc++-3.a
fi

cmake -S /port -B /work/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS="$CFLAGS68K" -DCMAKE_CXX_FLAGS="$CXXFLAGS68K" \
  -DCMAKE_C_FLAGS_RELEASE="" -DCMAKE_CXX_FLAGS_RELEASE="" \
  -DCMAKE_EXE_LINKER_FLAGS="-Wl,-Map=/work/build/stratagus.map" $EXTRA >/work/configure.log 2>&1 \
  || { tail -30 /work/configure.log; exit 1; }

rm -f /work/build/stratagus /out/stratagus /out/stratagus.debug
cmake --build /work/build -j "$(nproc)" -- -k 0 >/work/build.log 2>&1 || true
cp /work/build.log /out/build.log
echo "failed steps: $(grep -c '^FAILED' /work/build.log)"
[ -f /work/build/stratagus ] || exit 1
cp /work/build/stratagus /out/stratagus.debug
cp /work/build/stratagus.map /out/ 2>/dev/null || true
m68k-amigaos-strip -o /out/stratagus /work/build/stratagus
ls -l /out/stratagus /out/stratagus.debug
