#!/bin/sh
# Runs the benchmark scene (8 AI, "Garden of war") of the Amiga build on a real Amiga through AmiAgent
# and prints the timing lines. SDL dummy drivers: no picture, no sound; logic and drawing to memory.
# Usage: sh tools/bench_amiga.sh [-put] [-cfg FILE] [-dir AMIGA-DIR] [-script LUA] [last cycle] [step] [first drawn cycle]
#   -put     upload build/amiga/stratagus and tools/amiga/run-bench first
#   -cfg     AmiAgent config (default C:/amiga-dev/amiagent.cfg = Amiga 1; amiagent-2.cfg = Amiga 2)
#   -dir     test directory on the Amiga with data/ in it (default WorkSD:Games/AmiWargus-test)
#   -script  start script (default scripts/singleplayer.lua = AI difficulty 1)
# The game is stopped after AMIW_BENCH_TIMEOUT seconds (default 300): tests on the Amigas stay short.
# Take the lock of the machine first (C:/amiga-dev/locks/lock.py). The result is copied to build/amiga/amibench.txt.
cd "$(dirname "$0")/.."
export PYTHONIOENCODING=utf-8
CFG=C:/amiga-dev/amiagent.cfg
DIR=WorkSD:Games/AmiWargus-test
SCRIPT=scripts/singleplayer.lua
PUT=0
while [ $# -gt 0 ]; do
  case "$1" in
    -put) PUT=1; shift ;;
    -cfg) CFG=$2; shift 2 ;;
    -dir) DIR=$2; shift 2 ;;
    -script) SCRIPT=$2; shift 2 ;;
    *) break ;;
  esac
done
LAST=${1:-900}; STEP=${2:-300}; FF=${3:-$LAST}
R="python ../Settlers/tools/amiga_remote.py --config $CFG"
if timeout 20 $R run Status 2>/dev/null | grep -q "stratagus"; then
  echo "stratagus is already running on the Amiga - not started"; exit 1
fi
if [ $PUT = 1 ]; then
  timeout 300 $R put build/amiga/stratagus "$DIR/stratagus" | tail -1
  timeout 60 $R put tools/amiga/run-bench "$DIR/run-bench" | tail -1
fi
timeout 30 $R start "Execute $DIR/run-bench $DIR/ $DIR/data $LAST $STEP $FF $SCRIPT" | tail -1
T0=$(date +%s)
while :; do
  sleep 5
  n=$(timeout 15 $R run Status 2>/dev/null | grep -c "stratagus")
  [ "$n" = "0" ] && break
  if [ $(( $(date +%s) - T0 )) -gt ${AMIW_BENCH_TIMEOUT:-300} ]; then
    # tests on the Amigas stay short: stop the game (Ctrl-C) and show what it measured so far
    echo "time limit of ${AMIW_BENCH_TIMEOUT:-300} s reached - stopping the game"
    timeout 30 $R stop stratagus | tail -1
    sleep 15
    break
  fi
done
echo "finished after about $(( $(date +%s) - T0 )) s (with loading)"
timeout 30 $R get RAM:amibench.txt build/amiga/amibench.txt >/dev/null || { echo "no RAM:amibench.txt"; timeout 20 $R run "Type RAM:amiw-out.txt" | tail -5; exit 1; }
awk '/^cycle/ {printf "%s u=%s h=%s wall=%s", $2, $4, $6, $10; for (i = 12; i <= NF; i += 2) printf " %s=%s", $i, $(i+1); print ""}' build/amiga/amibench.txt
