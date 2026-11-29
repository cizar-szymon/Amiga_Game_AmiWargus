#!/bin/sh
# Bug report 28 on the PC reference: load a saved game, wait for the victory window, optionally save from it.
# Usage: sh tools/test_victory_save.sh <upstream|fixed> <save name in build/pc-ref/user/wc2/save> [saveas] [last cycle]
#   upstream: scripts/stratagus.lua of upstream Wargus; fixed: build/scripts-amiga/scripts/stratagus.lua (the Amiga
#   scripts of tools/make_scripts_amiga.py, with the victory change).
# Without a victory the game ends at the last cycle (AMIW_BENCH, patch 0001; default 13600). A 640x480 window opens. Output: the AMIW28 lines of the game (stdout.txt of the Windows build) and errors.
R=$(cd "$(dirname "$0")/.." && pwd)
export PATH=/c/msys64/ucrt64/bin:$PATH
D=$R/build/pc-ref/data/scripts
cp "$R/tools/test_victory_save.lua" "$D/amiw28_test.lua"
python "$R/tools/make_scripts_amiga.py" >/dev/null || exit 1
cp "$R/build/scripts-amiga/scripts/stratagus.lua" "$D/amiw28_fixed.lua"
case "$1" in fixed) BASE=scripts/amiw28_fixed.lua ;; *) BASE=scripts/stratagus.lua ;; esac
OPT="base=$BASE,load=~save/$2"
[ -n "$3" ] && OPT="$OPT,saveas=$3"
cd "$R/build/pc-ref/stratagus" || exit 1
rm -f stdout.txt stderr.txt
export AMIW_BENCH=${4:-13600} AMIW_BENCH_STEP=100000 AMIW_BENCH_OUT=amiw28-bench.txt
./stratagus.exe -d ../data -u ../user -W 640x480 -c scripts/amiw28_test.lua -G "$OPT" &
PID=$!
T=300
while [ $T -gt 0 ] && kill -0 $PID 2>/dev/null; do sleep 1; T=$((T-1)); done
if kill -0 $PID 2>/dev/null; then kill $PID; echo "AMIW28 time limit: the game did not end"; fi
grep -a -h "AMIW28" stdout.txt
grep -a -h "rror" stderr.txt | grep -v -i music
# the test scripts must not stay in the data (tools/make_release.sh copies data/scripts)
rm -f "$D/amiw28_test.lua" "$D/amiw28_fixed.lua"
