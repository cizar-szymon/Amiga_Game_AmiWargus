#!/bin/sh
# Benchmark scene on the PC reference: 8 AI players, map "Garden of war" (128x128),
# 30 game minutes (54000 cycles), drawing only in the last 2 minutes.
# Needs the build with patches/0001 (AMIW_BENCH). A 640x480 game window opens; do not close it.
# Usage: sh tools/bench_pc.sh [output file] [last cycle] [first drawn cycle] [AI difficulty 1-5] [extra -G options]
# Difficulty 1 (easy) is what upstream singleplayer.lua sets; 5 gives the AI bigger forces and shorter sleeps.
R=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$R/build/pc-ref/bench-8ai.txt}
case "$OUT" in /*|?:*) ;; *) OUT="$(pwd)/$OUT" ;; esac   # the script changes directory below
export PATH=/c/msys64/ucrt64/bin:$PATH
export AMIW_BENCH=${2:-54000} AMIW_BENCH_FF=${3:-50400} AMIW_BENCH_STEP=1800 AMIW_BENCH_OUT="$OUT"
cd "$R/build/pc-ref/stratagus" || exit 1
# upstream singleplayer.lua with the hard-coded difficulty replaced
sed "s/GameSettings.Difficulty = 1 -- easy mode/GameSettings.Difficulty = ${4:-1}/" ../data/scripts/singleplayer.lua > ../data/scripts/amibench.lua
grep -q "GameSettings.Difficulty = ${4:-1}" ../data/scripts/amibench.lua || { echo "difficulty line not found"; exit 1; }
./stratagus.exe -d ../data -u ../user -W 640x480 -b -c scripts/amibench.lua \
  -G "map=maps/skirmish/(8)garden-of-war.smp.gz,type=1,aiplayers=8${5:+,$5}"
awk '{printf "%s u=%s h=%s wall=%s", $2,$4,$6,$10; for(i=12;i<=NF;i+=2) printf " %s=%s",$i,$(i+1); print ""}' "$OUT"
