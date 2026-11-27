"""Profile of the game itself (without loading and menus).

The game prints at exit which profiler samples fell between its first and last drawn game frame
("AmiWargus profiler samples of the game"). This resolves only those.
Usage: python tools/prof_game.py OUT.txt PROFILE.txt SYMS.txt [N]
"""
import bisect
import collections
import sys

out, prof, syms = sys.argv[1:4]
top = int(sys.argv[4]) if len(sys.argv) > 4 else 40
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
key = "first-last outside): "
i = text.index("profiler samples of the game")
item = text[text.index(key, i) + len(key):].splitlines()[0].split()[0]
a, b = item.split(":")
s0, s1 = map(int, a.split("-"))
m0, m1 = map(int, b.split("-"))
count = collections.Counter()
for pc in inside[s0:s1]:
    k = bisect.bisect_right(addrs, pc) - 1
    count[names[k][:90] if k >= 0 else hex(pc)] += 1
for pc in outside[m0:m1]:
    count["(outside the game code, block %08x)" % (pc & ~0xFFFF)] += 1
total = (s1 - s0) + (m1 - m0)
print("# %d samples of the game (%.1f s at 50 Hz): %d in the game code, %d outside" % (total, total / 50.0, s1 - s0, m1 - m0))
for name, n in count.most_common(top):
    print("%5.1f%% %5d  %s" % (100.0 * n / max(total, 1), n, name))
