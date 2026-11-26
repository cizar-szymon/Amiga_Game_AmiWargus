"""Stand-in Warcraft II archive with empty entries, for wartool.

Usage: make_empty_war.py FILE TYPE [ENTRIES]

The user's package has SNDDAT.WAR (type 2000, campaign speech) equal to
STRDAT.WAR and no MUDDAT.CUD (type 6000, videos), and wartool hangs on both.
A valid archive with empty entries lets wartool finish; the speech files then
come out empty and videos are not converted.
"""
import struct, sys
path, typ = sys.argv[1], int(sys.argv[2])
n = int(sys.argv[3]) if len(sys.argv) > 3 else 100
head = struct.pack("<IHH", 0x19, n, typ)
base = len(head) + 4 * n
offs = b"".join(struct.pack("<I", base + 4 * i) for i in range(n))
open(path, "wb").write(head + offs + b"\0" * (4 * n + 8))
