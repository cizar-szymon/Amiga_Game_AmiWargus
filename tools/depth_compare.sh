#!/bin/sh
# Frame times of one build for several scenes and frame depths, on a real Amiga (tools/frame_amiga.sh).
# Usage: sh tools/depth_compare.sh <name> <depths, e.g. "16 32"> [frame_amiga.sh options, e.g. -cfg FILE -lock amiga2]
# Scenes: human with the fog of war and 2 AI players (as in docs/PORTING.md), the view standing still,
# scrolling down, and every frame drawn in full (AMIW_INCR=0: the cost of a frame after a jump of the view).
# Results: docs/depth-<name>-<scene>-<depth>-<date>.txt and a summary (tools/depth_summary.py).
cd "$(dirname "$0")/.."
NAME=$1; DEPTHS=$2; shift 2
DATE=$(date +%Y-%m-%d)
for depth in $DEPTHS; do
  for scene in stand scroll full; do
    case $scene in
      stand) OPT="" ;;
      scroll) OPT="-scroll 2" ;;
      full) OPT="-full" ;;
    esac
    rm -f build/amiga/amibench.txt
    sh tools/frame_amiga.sh "$@" -type 0 -ais 2 -depth $depth $OPT 1200 400 >/dev/null 2>&1
    if [ -f build/amiga/amibench.txt ]; then
      cp build/amiga/amibench.txt docs/depth-$NAME-$scene-$depth-$DATE.txt
      python tools/depth_summary.py "$NAME $scene $depth" docs/depth-$NAME-$scene-$depth-$DATE.txt
    else
      echo "$NAME $scene $depth: no result"
    fi
  done
done
