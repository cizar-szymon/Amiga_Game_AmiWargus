#!/bin/bash
# Compile every Stratagus source that passes the syntax probe to an object file with the
# m68k-amigaos compiler and list the symbols nothing defines (what the Amiga layer must provide).
# Run by: docker run ... -v build/probe:/t -v upstream/stratagus:/up:ro -v build/pc-ref/stratagus:/gen:ro
FL="-std=gnu++17 -c -O2 -fsigned-char -m68040 -mtune=68060 -mhard-float -mcrt=nix20 -fno-threadsafe-statics -w
 -DNDEBUG -DUSE_ZLIB -DUSE_GAME_DIR -DHAVE_STRNLEN -DHAVE_GETOPT
 -I/up/src/include -I/gen -I/up/third-party/SDL/include -I/up/third-party/SDL_image/include -I/up/third-party/SDL_mixer/include
 -I/up/third-party/guisan/include -I/up/third-party/lua-5.1.5/toluapp/include -I/up/third-party/lua-5.1.5/src -I/gen/lua/src/lua-build
 -I/up/third-party/spiritless_po/include -I/up/third-party/zlib -I/gen/zlib/src/zlib-build"
export FL
mkdir -p /obj
grep "^0 " /t/result.txt | cut -d' ' -f2 > /tmp/ok.txt
xargs -P 12 -I{} sh -c 'f={}; n=$(echo "$f" | tr "/" "_"); m68k-amigaos-g++ $FL "$f" -o /obj/$n.o 2>/dev/null || echo "FAIL $f"' < /tmp/ok.txt
echo "objects: $(ls /obj/*.o | wc -l)"
m68k-amigaos-size -t /obj/*.o | tail -1
m68k-amigaos-nm /obj/*.o | awk '$1 ~ /^[0-9a-f]+$/ && $2 ~ /[TDBRCVWtdbr]/ {print $3}' | sort -u > /tmp/def.txt
m68k-amigaos-nm /obj/*.o | awk '$1 == "U" {print $2}' | sort -u > /tmp/und.txt
comm -23 /tmp/und.txt /tmp/def.txt > /t/undefined.txt
echo "undefined: $(wc -l < /t/undefined.txt)"
for p in _SDL_ _Mix_ _IMG_ _lua _tolua _png_ _gz _inflate _BZ2 ; do echo "$p $(grep -c "^$p" /t/undefined.txt)"; done
# 64-bit MULS.L/DIVS.L check (traps on the 68060)
m68k-amigaos-objdump -d -m m68k:68060 /obj/*.o 2>/dev/null | grep -cE "(mul|div)[su]l .*,%d[0-7]:%d[0-7]" | sed 's/^/64-bit mul\/div instructions: /'
