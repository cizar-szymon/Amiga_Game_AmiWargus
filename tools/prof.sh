#!/bin/sh
# Fetch RAM:amiw-prof.txt from the Amiga and print the top functions.
#   sh tools/prof.sh [N] [amiagent config]
# The program must have run with the variable AMIW_PROFILE set ("Set AMIW_PROFILE 1").
# Symbols: nm of build/amiga/stratagus.debug, which must be the build that ran on the Amiga.
cd "$(dirname "$0")/.."
CFG=${2:-C:/amiga-dev/amiagent-2.cfg}
python ../Settlers/tools/amiga_remote.py --config "$CFG" get RAM:amiw-prof.txt build/amiga/amiw-prof.txt >/dev/null || exit 1
MSYS_NO_PATHCONV=1 docker run --rm -v "$(pwd -W 2>/dev/null || pwd)/build/amiga:/out" amigadev/crosstools:m68k-amigaos-gcc10 \
  sh -c 'm68k-amigaos-nm -n -C /out/stratagus.debug > /out/stratagus.syms'
python tools/prof.py build/amiga/amiw-prof.txt build/amiga/stratagus.syms ${1:-40}
