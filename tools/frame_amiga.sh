#!/bin/sh
# Frame timing of the Amiga build on a real Amiga, with the RTG screen open: uploads the build,
# runs the start of the 8-AI scene with every frame drawn and prints milliseconds per frame for
# the parts of a frame. Takes and releases the lock itself; the game is stopped after the limit.
# Usage: sh tools/frame_amiga.sh [-cfg FILE] [-lock NAME] [-shot FILE.png] [-tips] [-type 0|1] [cycles] [limit seconds]
#   -ff N: the first N game cycles run without drawing (a later, busier state of the game), then
#          <cycles> cycles with every frame drawn
#   -type 0: normal game with the fog of war (default 1: machine against machine, map revealed)
#   -ais N: AI players; -scroll D: the map scrolls all the time (1 up, 2 down, 4 left, 8 right)
#   -sound: with sound through Paula (the run is silent without it)
#   -depth 16|32: the frame composed in 16 or 32 bits (default 8); -full: every frame drawn in full (AMIW_INCR=0)
#   -res WxH: screen size (default 640x480)
#   -dir D: the program directory on the Amiga (default WorkSD:Games/AmiWargus-test)
#   defaults: Amiga 1 (C:/amiga-dev/amiagent.cfg, lock amiga1), 100 cycles, 120 s
# Result file: build/amiga/amibench.txt
cd "$(dirname "$0")/.."
export PYTHONIOENCODING=utf-8
CFG=C:/amiga-dev/amiagent.cfg
LOCK=amiga1
SHOT=
KEEP_TIPS=0
FF=0
GTYPE=1
AIS=8
SCROLL=0
SOUND=OFF
DEPTH=8
FULL=NO
RES=640x480
while [ $# -gt 0 ]; do
  case "$1" in
    -tips) KEEP_TIPS=1; shift ;;
    -ff) FF=$2; shift 2 ;;
    -type) GTYPE=$2; [ "$2" = 0 ] && AIS=7; shift 2 ;;
    -ais) AIS=$2; shift 2 ;;
    -scroll) SCROLL=$2; shift 2 ;;
    -sound) SOUND=ON; shift ;;
    -depth) DEPTH=$2; shift 2 ;;
    -full) FULL=FULL; shift ;;
    -res) RES=$2; shift 2 ;;
    -dir) D=$2; DIRSET=1; shift 2 ;;
    -cfg) CFG=$2; shift 2 ;;
    -lock) LOCK=$2; shift 2 ;;
    -shot) SHOT=$2; shift 2 ;;
    *) break ;;
  esac
done
CYCLES=${1:-100}; LIMIT=${2:-120}
[ -f build/amiga/stratagus ] || { echo "no build/amiga/stratagus (the build failed?) - nothing started"; exit 1; }
[ -n "$DIRSET" ] || D=WorkSD:Games/AmiWargus-test
R="python ../Settlers/tools/amiga_remote.py --config $CFG"
python C:/amiga-dev/locks/lock.py take $LOCK amiwargus "pomiar klatki, ekran RTG, limit $LIMIT s" || exit 1
trap 'python C:/amiga-dev/locks/lock.py release $LOCK amiwargus >/dev/null' EXIT
if timeout 20 $R run Status 2>/dev/null | grep -q stratagus; then echo "stratagus already runs there"; exit 1; fi
timeout 300 $R put build/amiga/stratagus $D/stratagus | tail -1
timeout 60 $R put tools/amiga/run-bench $D/run-bench >/dev/null
timeout 30 $R start "Execute $D/run-bench $D/ $D/data $((FF + CYCLES)) 50 $FF scripts/singleplayer.lua ON $GTYPE $AIS $SCROLL $SOUND $DEPTH $FULL $RES" >/dev/null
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
  # with sound the game loads longer (all effects are read at the start): Esc every 10 s up to 150 s
  if [ $KEEP_TIPS = 0 ] && [ $ESC_DONE -ge 1 ] && [ $(( $(date +%s) - T0 )) -gt $(( 25 + ESC_DONE * 10 )) ] && [ $ESC_DONE -lt 13 ]; then
    timeout 20 $R key esc --window "" >/dev/null 2>&1; ESC_DONE=$(( ESC_DONE + 1 ))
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
awk -v ff=$FF '/^cycle/ && $2 > ff {
  f = $8; printf "cycle %s units=%s frames=%s, ms per frame:", $2, $4, f
  for (i = 12; i <= NF; i += 2) if ($i ~ /^(fow|draw|present|\(d-.*\)|\(p-.*\))$/) {
    split($(i+1), a, "/"); gsub(",", ".", a[1]); printf " %s=%.1f", $i, a[1] * 50 / f / 1000 }
  gsub(",", ".", $10); printf " | frame total %.1f ms\n", $10 * 50 / f / 1000
}' build/amiga/amibench.txt
