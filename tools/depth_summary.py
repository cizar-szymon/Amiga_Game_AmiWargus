"""Average milliseconds per frame of one amibench.txt (tools/frame_amiga.sh), over the steps with the
game picture only: steps while a menu is open (the "Tips" window at the start, (d-gui) over 2 ms per
frame) and steps with fewer frames than half the cycles (fast forward) are left out.
Usage: python tools/depth_summary.py LABEL AMIBENCH.txt"""
import re
import sys

label, path = sys.argv[1], sys.argv[2]
keys = ["draw", "present", "fow", "(d-map)", "(d-map-bg)", "(d-ui)", "(d-gui)", "(p-scroll)"]
sums = dict.fromkeys(keys, 0.0)
wall = 0.0
frames = 0
steps = 0
for line in open(path, encoding="latin-1"):
    m = re.match(r"cycle (\d+) units (\d+) hash \S+ frames (\d+) wall_us_per_cycle ([\d,]+)", line)
    if not m or int(m.group(1)) == 0:
        continue
    f = int(m.group(3))
    if f * 2 < 50:
        # a step of the fast forward (-ff): its few frames carry the logic of all 50 cycles
        continue
    vals = {k: float(v.replace(",", ".")) for k, v in re.findall(r"(\(?[a-z-]+\)?) ([\d,]+)/\d+", line)}
    # the values are microseconds per game cycle over the step of 50 cycles (as in frame_amiga.sh)
    if vals.get("(d-gui)", 0) * 50 / f / 1000 > 2:  # a menu is open
        continue
    for k in keys:
        sums[k] += vals.get(k, 0) * 50
    wall += float(m.group(4).replace(",", ".")) * 50
    frames += f
    steps += 1
if not frames:
    print(label + ": no game frames")
    sys.exit(0)
parts = " ".join("%s=%.1f" % (k, sums[k] / frames / 1000) for k in keys)
print("%s: %d steps, %d frames, frame %.1f ms (%.1f per second) | %s" % (
    label, steps, frames, wall / frames / 1000, frames * 1e6 / wall, parts))
