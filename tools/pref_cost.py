"""What the settings of the Preferences menu cost on the test Amiga 2.

For every case: the preferences of the test install (RAM:amiwuser/wc2/preferences.lua) with the
case's values, one run of tools/amiga/run-pace (skirmish with 8 AI, fog, the view scrolling to and
fro, 1500 cycles, no frame skipping, no sound), then the timers of cycles 500..1500 from
RAM:amibench.txt. The preferences are put back at the end. Take the amiga2 lock first.
Usage: python tools/pref_cost.py [case ...]        (no case: all)
"""
import os
import re
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REMOTE = [sys.executable, os.path.join(ROOT, "..", "Settlers", "tools", "amiga_remote.py"),
          "--config", "C:/amiga-dev/amiagent-2.cfg"]
D = "WorkSD:Games/AmiWargus-test"
PREFS = "RAM:amiwuser/wc2/preferences.lua"
TMP = os.path.join(ROOT, "build", "probe", "pref_cost.lua")
BASE = os.path.join(ROOT, "build", "probe", "pref_cost_base.lua")

CASES = [
    ("as set (base)", {}),
    ("fog type enhanced", {"FogOfWarType": '"enhanced"'}),
    ("fog enhanced + bilinear", {"FogOfWarType": '"enhanced"', "FogOfWarBilinear": "true"}),
    ("fog type tiled", {"FogOfWarType": '"tiled"'}),
    ("fog of war off", {"FogOfWar": "false"}),
    ("enhanced effects off", {"EnhancedEffects": "false"}),
    ("show damage on", {"ShowDamage": "true"}),
    ("mirrored buildings on", {"UseFancyBuildings": "true"}),
    ("viewports 1 + 1", {"ViewportMode": "1"}),
    ("viewports quad", {"ViewportMode": "4"}),
    ("hardware cursor on", {"HardwareCursor": "true"}),
    ("simplified targeting off", {"SimplifiedAutoTargeting": "false"}),
    ("minimap without terrain", {"MinimapWithTerrain": "false"}),
]
SHOW = ("units", "ai", "fow", "minimap", "draw", "present")


def remote(*args):
    env = dict(os.environ, PYTHONIOENCODING="utf-8")
    return subprocess.run(REMOTE + list(args), capture_output=True, text=True, encoding="utf-8", errors="replace", env=env).stdout


def running():
    return "stratagus" in remote("run", "Status")


def run_case(values):
    text = open(BASE, encoding="latin-1", newline="").read()
    for key, value in values.items():
        text, n = re.subn(r"(wc2\.preferences\.%s = ).*" % key, lambda m: m.group(1) + value, text)
        if n != 1:
            text += "wc2.preferences.%s = %s\n" % (key, value)
    open(TMP, "w", encoding="latin-1", newline="").write(text)
    remote("put", TMP, PREFS)
    remote("start", "Execute %s/run-pace %s/ %s/data 1500 0 nosound=NOSOUND" % (D, D, D))
    time.sleep(50)
    for _ in range(40):
        remote("key", "esc", "--window", "AmiWargus")
        time.sleep(5)
        if not running():
            break
    else:
        remote("stop", "stratagus")
        time.sleep(30)
        return None
    time.sleep(2)
    rows = []
    for line in remote("run", "Type RAM:amibench.txt").splitlines():
        m = re.match(r"cycle (\d+) .*wall_us_per_cycle ([\d,]+) \| (.*)", line)
        if m and int(m.group(1)) >= 1000:
            row = {"wall": float(m.group(2).replace(",", "."))}
            for name, us in re.findall(r"(\S+) ([\d,]+)/\d+", m.group(3)):
                row[name] = float(us.replace(",", "."))
            rows.append(row)
    if not rows:
        return None
    return {k: sum(r.get(k, 0.0) for r in rows) / len(rows) / 1000.0 for k in ("wall",) + SHOW}


def main():
    want = sys.argv[1:]
    if running():
        sys.exit("the game is running on the Amiga")
    remote("get", PREFS, BASE)
    print("%-26s %7s | %s" % ("case (ms per cycle)", "wall", " ".join("%7s" % s for s in SHOW)), flush=True)
    try:
        for label, values in CASES:
            if want and not any(w in label for w in want):
                continue
            r = run_case(values)
            if r is None:
                print("%-26s did not finish" % label, flush=True)
            else:
                print("%-26s %7.2f | %s" % (label, r["wall"], " ".join("%7.2f" % r[s] for s in SHOW)), flush=True)
    finally:
        remote("put", BASE, PREFS)


if __name__ == "__main__":
    main()
