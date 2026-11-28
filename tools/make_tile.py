"""Tile candidates for the WARP HUB catalog (224x140, 256 colours, like WarpHub/tools/make_images.py).
Sources are the extracted game pictures (build/pc-ref/data, Blizzard data: the tile is a small picture
for the catalog only). No "Warcraft" logo (decision of the WARP HUB coordinator, 26.11.2026).
Usage: python tools/make_tile.py OUTDIR
Writes OUTDIR/tile-<name>.png and OUTDIR/tiles-preview.png (all candidates side by side, 2x).
"""
import os
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UI = os.path.join(ROOT, "build", "pc-ref", "data", "graphics", "ui")
W, H = 224, 140

# name: (picture, crop box x0 y0 x1 y1 with the 1.6 ratio of the tile)
CANDIDATES = {
    "defeat-orc-tower": ("human/defeat.png", (0, 50, 640, 450)),
    "victory-knight": ("human/victory.png", (0, 30, 640, 430)),
    "title-orc": ("title.png", (384, 250, 640, 410)),
    "menu-sketch": ("Menu_background_without_title.png", (0, 40, 640, 440)),
}


def tile(src, box):
    im = Image.open(os.path.join(UI, src)).convert("RGB").crop(box)
    im = im.resize((W, H), Image.LANCZOS)
    return im.quantize(colors=256, method=Image.MEDIANCUT, dither=Image.NONE)


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    tiles = []
    for name, (src, box) in CANDIDATES.items():
        t = tile(src, box)
        t.save(os.path.join(out, "tile-%s.png" % name))
        tiles.append(t.convert("RGB"))
    sheet = Image.new("RGB", ((W + 8) * len(tiles), H), (40, 40, 40))
    for i, t in enumerate(tiles):
        sheet.paste(t, (i * (W + 8), 0))
    sheet = sheet.resize((sheet.width * 2, sheet.height * 2), Image.NEAREST)
    sheet.save(os.path.join(out, "tiles-preview.png"))
    print("written", ", ".join(CANDIDATES))


if __name__ == "__main__":
    main()
