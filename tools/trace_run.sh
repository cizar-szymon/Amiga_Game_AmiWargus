#!/bin/sh
# Starts the traced Amiga build in WinUAE and shows where the start-up trace ends.
# Usage: sh tools/trace_run.sh [seconds to wait] [program arguments...]
# Needs a build made with: sh tools/build_amiga.sh -DAMIW_TRACE=ON
# The last "ctor +offset" line (if the run stopped inside the constructors) is resolved to a symbol.
cd "$(dirname "$0")/.."
WAIT=${1:-10}
[ $# -gt 0 ] && shift
ARGS=${*:--h}
R="python ../Settlers/tools/amiga_remote.py --config C:/amiga-dev/amiagent-winuae.cfg"
powershell -NoProfile -ExecutionPolicy Bypass -File tools/winuae_restart.ps1 || exit 1
timeout 20 $R run "Delete RAM:amiw-trace.txt RAM:amiw-out.txt QUIET" >/dev/null
timeout 60 $R start "AMIW:stratagus >RAM:amiw-out.txt $ARGS" | tail -1
sleep "$WAIT"
rm -f build/amiga/trace.txt build/amiga/out.txt
timeout 10 $R get RAM:amiw-trace.txt build/amiga/trace.txt >/dev/null 2>&1
timeout 10 $R get RAM:amiw-out.txt build/amiga/out.txt >/dev/null 2>&1
echo "--- trace: $(wc -l < build/amiga/trace.txt) lines, without constructors:"
grep -v "^ctor +" build/amiga/trace.txt
LAST=$(tail -1 build/amiga/trace.txt)
case "$LAST" in
  "ctor +"*)
    OFF=${LAST#ctor +}
    MSYS_NO_PATHCONV=1 docker run --rm -e OFF="$OFF" -v "$(pwd -W 2>/dev/null || pwd)/build/amiga:/out:ro" \
      amigadev/crosstools:m68k-amigaos-gcc10 bash -c '
        B=$(m68k-amigaos-nm /out/stratagus.debug | awk "\$3==\"_amiw_trace\"{print \$1}")
        A=$(printf "%08x" $(( (16#$B + 16#$OFF) & 0xffffffff )))
        echo "stopped in the constructor at $A:"
        m68k-amigaos-nm -C /out/stratagus.debug | awk -v a=$A "\$1==a"' ;;
esac
echo "--- program output (last lines):"
tail -15 build/amiga/out.txt 2>/dev/null
echo "--- still running: $(timeout 10 $R run Status 2>/dev/null | grep -c 'AMIW:stratagus')"
