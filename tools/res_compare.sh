#!/bin/sh
# Heavy scene at several screen sizes and frame depths, on a real Amiga (tools/frame_amiga.sh).
# Scene: 8 AI players on the revealed map, after FF game cycles without drawing (a later, busier game),
# then CYCLES cycles drawn: scrolling down (incremental drawing) and every frame in full.
# Usage: sh tools/res_compare.sh <name> [frame_amiga.sh options, e.g. -cfg FILE -lock amiga2]
#   RUNS="640x480:8:scroll 800x600:8:full ..." chooses the runs (default: the list below)
# Results: docs/res-<name>-<res>-<depth>-<scene>-<date>.txt and a summary line each (tools/depth_summary.py).
cd "$(dirname "$0")/.."
NAME=$1; shift
FF=${FF:-7200}
CYCLES=${CYCLES:-400}
DATE=$(date +%Y-%m-%d)
RUNS=${RUNS:-"640x480:8:scroll 640x480:16:scroll 800x600:8:scroll 800x600:16:scroll 640x480:8:full 640x480:16:full 800x600:8:full"}
for run in $RUNS; do
  res=${run%%:*}; rest=${run#*:}; depth=${rest%%:*}; scene=${rest#*:}
  case $scene in
    scroll) OPT="-scroll 2" ;;
    full) OPT="-full" ;;
  esac
  rm -f build/amiga/amibench.txt
  sh tools/frame_amiga.sh "$@" -ff $FF -res $res -depth $depth $OPT $CYCLES 420 >/dev/null 2>&1
  out=docs/res-$NAME-$res-$depth-$scene-$DATE.txt
  if [ -f build/amiga/amibench.txt ]; then
    cp build/amiga/amibench.txt $out
    python tools/depth_summary.py "$res $depth-bit $scene" $out
  else
    echo "$res $depth-bit $scene: no result"
  fi
done
