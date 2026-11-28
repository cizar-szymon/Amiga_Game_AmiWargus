"""Names of at most 30 characters in the data drawer of the full release (FFS on Work:, WARP HUB).

Some files that wartool writes have longer names. In the full package they get short names and the
scripts that name them are changed the same way; the public package keeps the long names (its scripts
must match the data the player extracts with wartool).
Usage: python tools/shorten_names.py <AmiWargus/data>
"""
import os
import shutil
import sys

LIMIT = 30
# file renamed -> (new name, scripts and the text that names it)
RENAMES = {
    "graphics/ui/bloodlust,haste,slow,invisible,shield.png":
        ("graphics/ui/spells-bloodlust-shield.png", ["scripts/ui.lua"]),
    "graphics/ui/human/widgets/checkbox-pressed-unselected.png":
        ("graphics/ui/human/widgets/checkbox-pressed-unsel.png", ["scripts/guichan.lua"]),
    "graphics/ui/orc/widgets/checkbox-pressed-unselected.png":
        ("graphics/ui/orc/widgets/checkbox-pressed-unsel.png", ["scripts/guichan.lua"]),
    "graphics/ui/orc/Smashing_of_Lordaeron_scroll.png":
        ("graphics/ui/orc/Smashing_of_Lordaeron.png", ["scripts/orc/campaign1.lua", "scripts/orc/campaign2.lua"]),
    "campaigns/human/interface/Act_I_-_Shores_of_Lordareon.png":
        ("campaigns/human/interface/Act_I_Shores_of_Lordareon.png", ["scripts/human/campaign1.lua"]),
    "sounds/missiles/catapult-ballista_attack.wav.gz":
        ("sounds/missiles/catapult-ballista_atk.wav.gz", ["scripts/sound.lua"]),
}
DROP = ["graphics/ui/Menu_background_without_title.png", "maps/test"]  # not used by the game
MAP_EXTS = (".smp.gz", ".sms.gz", ".smp", ".sms", ".txt")


def replace_in(data, rel, old, new):
    path = os.path.join(data, rel)
    s = open(path, "rb").read()
    a, b = old.encode("latin-1"), new.encode("latin-1")
    if a not in s:
        sys.exit("%s: %r not found" % (rel, old))
    open(path, "wb").write(s.replace(a, b))


def main():
    data = sys.argv[1]
    for rel in DROP:
        path = os.path.join(data, rel)
        if os.path.isdir(path):
            shutil.rmtree(path)
        elif os.path.exists(path):
            os.remove(path)
    for old, (new, scripts) in RENAMES.items():
        os.rename(os.path.join(data, old), os.path.join(data, new))
        # the scripts name graphics from graphics/, sounds from sounds/ and sounds without .gz
        for prefix in ("graphics/", "sounds/", ""):
            if old.startswith(prefix) and prefix:
                o, n = old[len(prefix):], new[len(prefix):]
                break
        else:
            o, n = old, new
        if o.endswith(".wav.gz"):
            o, n = o[:-3], n[:-3]
        for sc in scripts:
            replace_in(data, sc, o, n)
    # maps: the base name is cut so that every part (.smp.gz, .sms.gz, .txt) fits; the engine finds the
    # .sms by the name of the .smp (map.cpp), so both get the same base
    maps = os.path.join(data, "maps")
    for root, _dirs, files in os.walk(maps):
        bases = {}
        for f in files:
            for ext in MAP_EXTS:
                if f.endswith(ext):
                    bases.setdefault(f[:-len(ext)], []).append(ext)
                    break
        for base, exts in bases.items():
            longest = max(len(e) for e in exts)
            if len(base) + longest <= LIMIT:
                continue
            short = base[:LIMIT - longest].rstrip("-")
            for ext in exts:
                os.rename(os.path.join(root, base + ext), os.path.join(root, short + ext))
    bad = [os.path.join(r, f) for r, ds, fs in os.walk(data) for f in fs + ds if len(f) > LIMIT]
    if bad:
        sys.exit("still longer than %d: %s" % (LIMIT, bad[:5]))
    print("names fit")


if __name__ == "__main__":
    main()
