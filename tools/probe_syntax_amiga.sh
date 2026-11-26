#!/bin/sh
# Syntax-only pass of all Stratagus sources with the m68k-amigaos compiler (no port changes yet).
FL="-std=gnu++17 -fsyntax-only -fsigned-char -m68040 -mtune=68060 -mhard-float -mcrt=nix20 -fno-threadsafe-statics -w
 -DNDEBUG -DUSE_ZLIB -DUSE_GAME_DIR -DHAVE_STRNLEN -DHAVE_GETOPT
 -I/up/src/include -I/gen -I/up/third-party/SDL/include -I/up/third-party/SDL_image/include -I/up/third-party/SDL_mixer/include
 -I/up/third-party/guisan/include -I/up/third-party/lua-5.1.5/toluapp/include -I/up/third-party/lua-5.1.5/src -I/gen/lua/src/lua-build
 -I/up/third-party/spiritless_po/include -I/up/third-party/zlib -I/gen/zlib/src/zlib-build"
mkdir -p /t/err
check() { f=$1; n=$(echo "$f" | tr '/' '_'); m68k-amigaos-g++ $FL "$f" 2> /t/err/$n.txt; echo "$? $f"; }
export FL; export -f check 2>/dev/null
xargs -P 8 -I{} sh -c 'f={}; n=$(echo "$f" | tr "/" "_"); m68k-amigaos-g++ $FL "$f" 2> /t/err/$n.txt; echo "$? $f"' < /t/srcs.txt > /t/result.txt
echo "ok: $(grep -c "^0 " /t/result.txt)  failed: $(grep -vc "^0 " /t/result.txt)"
