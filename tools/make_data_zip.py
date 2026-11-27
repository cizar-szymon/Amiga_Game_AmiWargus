"""Pack the extracted game data for a test Amiga: build/pc-ref/data -> build/amiga/amiw-data.zip.

Left out: the original archives (*.war, *.sud, *.cud) that wartool copies next to its output and
the extraction log; the engine does not read them. The ZIP holds Blizzard data: it stays in build/
(not in git) and goes only to the user's own machines.
With the music rendered by tools/make_music.sh (build/music/out/*.aiff) it takes that in place of the
MIDI files and sets the music extension in scripts/wc2-config.lua to .aiff.
Usage: python tools/make_data_zip.py
"""
import os
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "build", "pc-ref", "data")
DST = os.path.join(ROOT, "build", "amiga", "amiw-data.zip")
SKIP_EXT = (".war", ".sud", ".cud", ".log")
SKIP_NAMES = ("portable-install", "amibench.lua")

MUSIC = os.path.join(ROOT, "build", "music", "out")  # tools/make_music.sh
have_music = os.path.isdir(MUSIC) and any(n.endswith(".aiff") for n in os.listdir(MUSIC))

# tools/make_scripts_amiga.py (build/scripts-amiga/scripts/...) and tools/make_font_pl.py (build/fonts-pl/*.png)
OVERLAYS = (os.path.join(ROOT, "build", "scripts-amiga"), os.path.join(ROOT, "build", "overlay-fonts"))
laid = set()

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
            for over in OVERLAYS:   # scripts changed for the Amiga, fonts with the Polish letters
                if os.path.isfile(os.path.join(over, os.path.relpath(path, SRC))):
                    path = os.path.join(over, os.path.relpath(path, SRC))
                    laid.add(os.path.normpath(path))
            with open(path, "rb") as f:
                data = f.read()
            if arc == "data/scripts/wc2-config.lua" and have_music:
                # the Amiga plays the music rendered by tools/make_music.sh, not the MIDI files
                data = data.replace(b'wargus.music_extension = ".mid"', b'wargus.music_extension = ".aiff"')
            if arc.startswith("data/music/") and name.lower().endswith(".mid") and have_music:
                continue
            z.writestr(info, data)
            count += 1
            size += os.path.getsize(path)
            if len(name) > 30:
                print("name longer than 30 characters (FFS limit):", arc)
with zipfile.ZipFile(DST, "a", zipfile.ZIP_STORED) as z:
    for over in OVERLAYS:   # files that only the overlay has (the Polish .po files)
        for base, _dirs, files in os.walk(over):
            for name in files:
                path = os.path.normpath(os.path.join(base, name))
                if path not in laid:
                    info = zipfile.ZipInfo.from_file(path, "data/" + os.path.relpath(path, over).replace("\\", "/"))
                    info.external_attr = 0o644 << 16
                    info.create_system = 3
                    with open(path, "rb") as f:
                        z.writestr(info, f.read())
                    count += 1
print("laid over the data: %d files, new: see above" % len(laid))
if have_music:
    with zipfile.ZipFile(DST, "a", zipfile.ZIP_STORED) as z:
        for name in sorted(os.listdir(MUSIC)):
            if name.endswith(".aiff"):
                info = zipfile.ZipInfo.from_file(os.path.join(MUSIC, name), "data/music/" + name)
                info.external_attr = 0o644 << 16
                info.create_system = 3
                with open(os.path.join(MUSIC, name), "rb") as f:
                    z.writestr(info, f.read())
                count += 1
                size += os.path.getsize(os.path.join(MUSIC, name))
else:
    print("no rendered music (tools/make_music.sh): the MIDI files go in and the game has no music")
print("%d files, %.1f MB -> %s (%.1f MB)" % (count, size / 1e6, DST, os.path.getsize(DST) / 1e6))
