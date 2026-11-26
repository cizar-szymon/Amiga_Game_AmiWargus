#!/bin/sh
# Frame timing of the Amiga build on a real Amiga, with the RTG screen open: uploads the build,
# runs the start of the 8-AI scene with every frame drawn and prints milliseconds per frame for
# the parts of a frame. Takes and releases the lock itself; the game is stopped after the limit.
# Usage: sh tools/frame_amiga.sh [-cfg FILE] [-lock NAME] [-shot FILE.png] [-tips] [cycles] [limit seconds]
#   defaults: Amiga 1 (C:/amiga-dev/amiagent.cfg, lock amiga1), 100 cycles, 120 s
# Result file: build/amiga/amibench.txt
cd "$(dirname "$0")/.."
export PYTHONIOENCODING=utf-8
CFG=C:/amiga-dev/amiagent.cfg
LOCK=amiga1
SHOT=
KEEP_TIPS=0
while [ $# -gt 0 ]; do
  case "$1" in
    -tips) KEEP_TIPS=1; shift ;;
    -cfg) CFG=$2; shift 2 ;;
    -lock) LOCK=$2; shift 2 ;;
    -shot) SHOT=$2; shift 2 ;;
    *) break ;;
  esac
done
CYCLES=${1:-100}; LIMIT=${2:-120}
[ -f build/amiga/stratagus ] || { echo "no build/amiga/stratagus (the build failed?) - nothing started"; exit 1; }
D=WorkSD:Games/AmiWargus-test
R="python ../Settlers/tools/amiga_remote.py --config $CFG"
python C:/amiga-dev/locks/lock.py take $LOCK amiwargus "pomiar klatki, ekran RTG, limit $LIMIT s" || exit 1
trap 'python C:/amiga-dev/locks/lock.py release $LOCK amiwargus >/dev/null' EXIT
if timeout 20 $R run Status 2>/dev/null | grep -q stratagus; then echo "stratagus already runs there"; exit 1; fi
timeout 300 $R put build/amiga/stratagus $D/stratagus | tail -1
timeout 60 $R put tools/amiga/run-bench $D/run-bench >/dev/null
timeout 30 $R start "Execute $D/run-bench $D/ $D/data $CYCLES 50 0 scripts/singleplayer.lua ON" >/dev/null
T0=$(date +%s)
SHOT_DONE=0
ESC_DONE=0
while :; do
  sleep 5
  n=$(timeout 15 $R run Status 2>/dev/null | grep -c stratagus)
  [ "$n" = "0" ] && break
  # the "Tips" window opens at the start; while a menu is open the whole screen is redrawn,
  # so it is closed with Esc to measure the normal game picture (-tips keeps it)
  if [ $KEEP_TIPS = 0 ] && [ $ESC_DONE = 0 ] && [ $(( $(date +%s) - T0 )) -gt 25 ]; then
    timeout 20 $R key esc --window "" >/dev/null 2>&1; ESC_DONE=1
  fi
  if [ -n "$SHOT" ] && [ $SHOT_DONE = 0 ] && [ $(( $(date +%s) - T0 )) -gt 40 ]; then
    timeout 90 $R shot "$SHOT" >/dev/null 2>&1; SHOT_DONE=1
  fi
  if [ $(( $(date +%s) - T0 )) -gt $LIMIT ]; then
    echo "limit reached - stopping the game"; timeout 20 $R stop stratagus >/dev/null; sleep 12; break
  fi
done
echo "finished after $(( $(date +%s) - T0 )) s"
timeout 30 $R get RAM:amibench.txt build/amiga/amibench.txt >/dev/null || { echo "no result file"; exit 1; }
awk '/^cycle/ && $2 > 0 {
  f = $8; printf "cycle %s frames=%s, ms per frame:", $2, f
  for (i = 12; i <= NF; i += 2) if ($i ~ /^(fow|draw|present|\(d-.*\))$/) {
    split($(i+1), a, "/"); gsub(",", ".", a[1]); printf " %s=%.1f", $i, a[1] * 50 / f / 1000 }
  gsub(",", ".", $10); printf " | frame total %.1f ms\n", $10 * 50 / f / 1000
}' build/amiga/amibench.txt
