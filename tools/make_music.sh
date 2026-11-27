#!/bin/sh
# Music for the Amiga build: the game's MIDI files rendered on the PC to sample files that the Amiga
# only has to play (decision of the user, 27.11.2026: no MIDI synthesis on the 68060).
#   MIDI -> FluidSynth with the General MIDI set of Windows (gm.dls) -> 22050 Hz stereo WAV
#        -> ffmpeg: 11025 Hz, mono, 8 bits signed, AIFF (the format the game's mixer runs in, so the
#           Amiga converts nothing: port/amiga/sdl/amiga_audio.c, patches/0008)
# The results come from the user's game data and from a Microsoft instrument set: they are for the
# user's own Amiga only and never go into git or a public release (build/ is ignored).
# Usage: sh tools/make_music.sh [source dir with .mid] [output dir]
# Needs MSYS2 UCRT64 fluidsynth and ffmpeg in the PATH.
R=$(cd "$(dirname "$0")/.." && pwd)
SRC=${1:-$R/build/pc-ref/data/music}
OUT=${2:-$R/build/music/out}
DLS=${AMIW_DLS:-C:/Windows/System32/drivers/gm.dls}
export PATH=/c/msys64/ucrt64/bin:$PATH
mkdir -p "$OUT" "$R/build/music/tmp"
n=0
for mid in "$SRC"/*.mid; do
  name=$(basename "$mid" .mid)
  tmp="$R/build/music/tmp/render.wav"
  rm -f "$tmp"
  # a copy under a plain name: FluidSynth did not open a file with an apostrophe in its name
  cp "$mid" "$R/build/music/tmp/in.mid"
  fluidsynth -ni -F "$tmp" -r 22050 -g 0.5 "$DLS" "$R/build/music/tmp/in.mid" >/dev/null 2>&1
  [ -s "$tmp" ] || { echo "render failed: $name"; continue; }
  # loudness to a common level, silence at the end cut, then the Amiga format
  ffmpeg -hide_banner -loglevel error -y -i "$tmp" \
    -af "silenceremove=stop_periods=-1:stop_duration=2:stop_threshold=-55dB,loudnorm=I=-14:TP=-1,aresample=11025:resampler=soxr" \
    -ac 1 -ar 11025 -c:a pcm_s8 -f aiff "$R/build/music/tmp/out.aiff" || { echo "convert failed: $name"; continue; }
  mv "$R/build/music/tmp/out.aiff" "$OUT/$name.aiff" # (ffmpeg did not open an output with an apostrophe in its name)
  n=$((n + 1))
  printf '%-28s %6d KB\n' "$name.aiff" $(( $(wc -c < "$OUT/$name.aiff") / 1024 ))
done
rm -f "$R/build/music/tmp/render.wav" "$R/build/music/tmp/in.mid"
echo "$n files, $(du -sk "$OUT" | cut -f1) KB in $OUT"
