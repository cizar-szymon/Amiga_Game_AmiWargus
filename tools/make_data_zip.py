"""Pack the extracted game data for a test Amiga: build/pc-ref/data -> build/amiga/amiw-data.zip.

Left out: the original archives (*.war, *.sud, *.cud) that wartool copies next to its output and
the extraction log; the engine does not read them. The ZIP holds Blizzard data: it stays in build/
(not in git) and goes only to the user's own machines.
Usage: python tools/make_data_zip.py
"""
import os
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "build", "pc-ref", "data")
DST = os.path.join(ROOT, "build", "amiga", "amiw-data.zip")
SKIP_EXT = (".war", ".sud", ".cud", ".log")
SKIP_NAMES = ("portable-install", "amibench.lua")

count = size = 0
with zipfile.ZipFile(DST, "w", zipfile.ZIP_STORED) as z:
    for base, _dirs, files in os.walk(SRC):
        for name in files:
            if name.lower().endswith(SKIP_EXT) or name in SKIP_NAMES:
                continue
            path = os.path.join(base, name)
            arc = "data/" + os.path.relpath(path, SRC).replace("\\", "/")
            info = zipfile.ZipInfo.from_file(path, arc)
            info.external_attr = 0o644 << 16
            info.create_system = 3
            with open(path, "rb") as f:
                z.writestr(info, f.read())
            count += 1
            size += os.path.getsize(path)
            if len(name) > 30:
                print("name longer than 30 characters (FFS limit):", arc)
print("%d files, %.1f MB -> %s (%.1f MB)" % (count, size / 1e6, DST, os.path.getsize(DST) / 1e6))
