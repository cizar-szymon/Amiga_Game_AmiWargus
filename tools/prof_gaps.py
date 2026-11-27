"""Which functions ran during the long frame gaps?

The game prints, at exit, the gaps over 60 ms with the range of profiler samples that fell into each
("AmiWargus gaps over 60 ms with profiler samples"). This resolves those samples.
Usage: python tools/prof_gaps.py OUT.txt PROFILE.txt SYMS.txt
  OUT.txt = RAM:amiw-out.txt of the run, PROFILE.txt = RAM:amiw-prof.txt, SYMS.txt = nm -n -C of the same build
"""
import bisect
import collections
import sys

out, prof, syms = sys.argv[1:4]
addrs, names = [], []
for line in open(syms, encoding="latin-1"):
    parts = line.rstrip("\n").split(" ", 2)
    if len(parts) == 3 and parts[1] in "tTwW":
        addrs.append(int(parts[0], 16))
        names.append(parts[2])
inside, outside = [], []
for line in open(prof, encoding="latin-1"):
    line = line.strip()
    if line.startswith("m "):
        outside.append(int(line[2:], 16))
    elif line and not line.startswith("#"):
        inside.append(int(line, 16))
text = open(out, encoding="latin-1").read()
key = "first-last outside):"
if key not in text or "gaps over 60 ms" not in text:
    sys.exit("no gap line in " + out)
start = text.index("gaps over 60 ms")
items = text[text.index(key, start) + len(key):].splitlines()[0].split()
for item in items:
    cycle, us, a, b = item.split(":")
    s0, s1 = map(int, a.split("-"))
    m0, m1 = map(int, b.split("-"))
    count = collections.Counter()
    for pc in inside[s0:s1]:
        i = bisect.bisect_right(addrs, pc) - 1
        count[names[i][:70] if i >= 0 else hex(pc)] += 1
    blocks = collections.Counter("outside %08x" % (pc & ~0xFFFF) for pc in outside[m0:m1])
    print("cycle %s, %d ms: %d samples in the game code, %d outside" % (cycle, int(us) // 1000, s1 - s0, m1 - m0))
    for name, n in (count + blocks).most_common(8):
        print("   %3d  %s" % (n, name))
