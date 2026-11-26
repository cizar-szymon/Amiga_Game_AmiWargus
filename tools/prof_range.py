"""Where inside one symbol do the profiler samples fall?

The profile (tools/prof.sh) gives every sample to the nearest symbol below it. When a function has
no symbol of its own, its samples are counted for the previous one. This prints the neighbours of a
symbol in the nm list and a histogram of the sample offsets inside it, to see whether the samples
really sit in that function.
Usage: python tools/prof_range.py PROFILE.txt SYMS.txt NAME-SUBSTRING [bucket bytes]
"""
import bisect
import collections
import sys

prof, syms, needle = sys.argv[1], sys.argv[2], sys.argv[3]
bucket = int(sys.argv[4]) if len(sys.argv) > 4 else 64
addrs, names = [], []
for line in open(syms, encoding="latin-1"):
    parts = line.rstrip("\n").split(" ", 2)
    if len(parts) == 3 and parts[1] in "tTwW":
        addrs.append(int(parts[0], 16))
        names.append(parts[2])
hits = collections.Counter()
for line in open(prof):
    line = line.strip()
    if not line or line[0] in "#m":
        continue
    off = int(line, 16)
    i = bisect.bisect_right(addrs, off) - 1
    if i >= 0 and needle in names[i]:
        hits[(i, (off - addrs[i]) // bucket)] += 1
if not hits:
    print("no samples in a symbol with", needle)
    sys.exit(0)
for i in sorted({k[0] for k in hits}):
    size = (addrs[i + 1] - addrs[i]) if i + 1 < len(addrs) else 0
    print("symbol %08x %s" % (addrs[i], names[i][:100]))
    print("  next symbol %08x %s (%d bytes later)" % (addrs[i + 1], names[i + 1][:80], size))
    total = sum(v for k, v in hits.items() if k[0] == i)
    for (j, b), n in sorted(hits.items()):
        if j == i and n * 200 >= total:
            print("  +%6d..%-6d %7d  %5.1f%%" % (b * bucket, b * bucket + bucket - 1, n, 100.0 * n / total))
