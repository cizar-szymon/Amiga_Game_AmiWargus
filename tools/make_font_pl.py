"""Add the Polish letters to the font pictures of the game (extracted data, build/pc-ref/data).

The fonts hold code page 437 (15 letters in a row, first is the space), which has no Polish letter
but the small o with acute. The 17 others are put together from what each font has - the letter, the
acute of the o, the dot of the i, the cedilla of the c turned into an ogonek, a stroke for the l -
and written into free places 0xc0..0xd0. The engine maps the Polish letters there when a font has
them (font.cpp, codepoint_to_codepage_index). The 7x6 font is drawn by hand below.

The result holds Blizzard's font: it goes to build/overlay-fonts (not in git), from there into the data
ZIP of tools/make_data_zip.py.  Usage: python tools/make_font_pl.py [--sheet FILE.png]
"""
import os
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "build", "pc-ref", "data", "graphics", "ui", "fonts")
DST = os.path.join(ROOT, "build", "overlay-fonts", "graphics", "ui", "fonts")
FONTS = (("game", 14, 14), ("large", 17, 17), ("small", 7, 6),
         ("small_episode_titles", 32, 35), ("large_episode_titles", 52, 50))
COLS = 15
T = 255   # transparent
SH = 5    # the shadow colour of every font
# place in the font, base letter, what is added
LETTERS = ((0xc0, "a", "ogonek"), (0xc1, "c", "acute"), (0xc2, "e", "ogonek"), (0xc3, "l", "stroke"),
           (0xc4, "n", "acute"), (0xc5, "s", "acute"), (0xc6, "z", "acute"), (0xc7, "z", "dot"),
           (0xc8, "A", "ogonek"), (0xc9, "C", "acute"), (0xca, "E", "ogonek"), (0xcb, "L", "stroke"),
           (0xcc, "N", "acute"), (0xcd, "O", "acute"), (0xce, "S", "acute"), (0xcf, "Z", "acute"),
           (0xd0, "Z", "dot"))

# The 7x6 font has capitals only and no free row: drawn by hand ('2' letter, '5' shadow).
SMALL = {
    "a": (".225...", "25525..", "22225..", "25525..", "25.25..", "55.525."),
    "c": ("..25...", ".225...", "25525..", "25.55..", "52255..", ".555..."),
    "e": ("22225..", "25555..", "2225...", "2555...", "22225..", "55525.."),
    "l": ("25.....", "25.25..", "2525...", "225....", "22225..", "55555.."),
    "n": ("...25..", "225.25.", "252525.", "255225.", "25.525.", "55..55."),
    "o": ("..25...", ".225...", "25525..", "25.25..", "52255..", ".555..."),
    "s": ("...25..", ".2225..", "2555...", ".2225..", "22225..", "5555..."),
    "z": ("...25..", "222225.", "...25..", ".255...", "222225.", "555555."),
    "z.": (".225...", "222225.", "...25..", ".255...", "222225.", "555555."),
}


class Font:
    def __init__(self, name, w, h):
        self.name, self.w, self.h = name, w, h
        self.im = Image.open(os.path.join(SRC, name + ".png"))
        assert self.im.mode == "P" and self.im.width == COLS * w, name
        self.px = self.im.load()

    def origin(self, code):
        i = code - 32
        return (i % COLS) * self.w, (i // COLS) * self.h

    def get(self, code):
        x0, y0 = self.origin(code)
        return [[self.px[x0 + x, y0 + y] for x in range(self.w)] for y in range(self.h)]

    def put(self, code, g):
        x0, y0 = self.origin(code)
        for y in range(self.h):
            for x in range(self.w):
                self.px[x0 + x, y0 + y] = g[y][x]


def rows_of(g):
    r = [y for y, row in enumerate(g) if any(p != T for p in row)]
    return (r[0], r[-1]) if r else None


def cols_of(g, main_only=False):
    c = [x for row in g for x, p in enumerate(row) if p != T and not (main_only and p == SH)]
    return (min(c), max(c)) if c else None


def center(g):
    c = cols_of(g, True) or cols_of(g)
    return (c[0] + c[1]) / 2.0


def empty(f):
    return [[T] * f.w for _ in range(f.h)]


def squash(f, g, n):
    """Take n rows out of the letter (as the font does for its own accented capitals), bottom stays."""
    top, bottom = rows_of(g)
    rows = list(range(top, bottom + 1))
    out = set()
    for j in range(n):
        want = top + int((bottom - top + 1) * (j + 0.5) / n)
        best = None
        for d in (0, 1, -1, 2, -2, 3, -3):
            y = want + d
            if y in out or y - 1 in out or y + 1 in out or y < top + 2 or y > bottom - 3:
                continue
            if g[y] == g[y + 1] or g[y] == g[y - 1]:
                best = y
                break
        if best is None:
            best = next(y for y in (want, want + 1, want - 1, want + 2) if y not in out)
        out.add(best)
    kept = [g[y] for y in rows if y not in out]
    res = empty(f)
    for i, row in enumerate(kept):
        res[bottom - len(kept) + 1 + i] = list(row)
    return res


def overlay(f, g, marks, dx, dy):
    for (x, y, p) in marks:
        xx, yy = x + dx, y + dy
        if 0 <= xx < f.w and 0 <= yy < f.h:
            g[yy][xx] = p


def with_shadow(f, g, mains):
    """mains: (x, y, colour) already in g; the shadow goes right and below, where nothing is."""
    for (x, y, _p) in mains:
        for (sx, sy) in ((x + 1, y), (x + 1, y + 1), (x, y + 1)):
            if 0 <= sx < f.w and 0 <= sy < f.h and g[sy][sx] == T:
                g[sy][sx] = SH


def mark_above(f, with_mark, plain):
    """The pixels of an accented letter above the plain one: [(x - centre, row, colour)], rows, gap."""
    a, b = f.get(with_mark), f.get(plain)
    ra, rb = rows_of(a), rows_of(b)
    if not ra or not rb or ra[0] >= rb[0]:
        return None
    marks = [(x, y, a[y][x]) for y in range(ra[0], rb[0]) for x in range(f.w) if a[y][x] != T]
    last = max(y for (_x, y, _p) in marks)
    c = int(round(center(b)))
    return {"marks": [(x - c, y - last, p) for (x, y, p) in marks], "rows": last - ra[0] + 1, "gap": rb[0] - last - 1}


def dot_of_i(f):
    g = f.get(ord("i"))
    r = rows_of(g)
    if not r:
        return None
    y = r[0]
    while y <= r[1] and any(p != T for p in g[y]):
        y += 1
    if y > r[1]:
        return None  # an i without a separate dot
    marks = [(x, yy, g[yy][x]) for yy in range(r[0], y) for x in range(f.w) if g[yy][x] != T]
    xs = [x for (x, _y, p) in marks if p != SH] or [x for (x, _y, _p) in marks]
    c = int(round((min(xs) + max(xs)) / 2.0))
    return {"marks": [(x - c, yy - (y - 1), p) for (x, yy, p) in marks], "rows": y - r[0], "gap": 1}


def add_above(f, base, mark, capital):
    g = f.get(ord(base))
    top = rows_of(g)[0]
    gap = mark["gap"] if not capital else 0
    need = mark["rows"] + gap - top
    if need > 0:
        g = squash(f, g, need)
        top = rows_of(g)[0]
    overlay(f, g, mark["marks"], int(round(center(g))), top - 1 - gap)
    return g


def add_ogonek(f, base):
    g = f.get(ord(base))
    c, cc = f.get(ord("c")), f.get(0x87)
    smooth = "titles" in f.name   # smoothed letters without the hard shadow: the cedilla is taken whole
    diff = [(x, y, cc[y][x]) for y in range(f.h) for x in range(f.w)
            if cc[y][x] != c[y][x] and cc[y][x] != T and (smooth or cc[y][x] != SH)]
    if smooth and diff:
        # only the body of the cedilla: the colours the letters are filled with, not the faint rim
        count = {}
        for row in c:
            for q in row:
                if q != T:
                    count[q] = count.get(q, 0) + 1
        body = sorted(count, key=count.get, reverse=True)[:2]
        diff = [d for d in diff if d[2] in body]
    if not diff:
        return g
    y0 = min(y for (_x, y, _p) in diff)
    xa = [x for (x, y, _p) in diff if y == y0][0]
    # where it hangs: the right end of the lowest row of the letter that is not all shadow
    bottom = max(y for y, row in enumerate(g) if any(p not in (T, SH) for p in row))
    ax = max(x for x, p in enumerate(g[bottom]) if p not in (T, SH))
    mains = []
    for (x, y, p) in diff:
        xx, yy = ax + (xa - x), bottom + 1 + (y - y0)   # mirrored: the hook opens to the right
        if 0 <= xx < f.w and 0 <= yy < f.h:
            g[yy][xx] = p
            mains.append((xx, yy, p))
    if not smooth:
        with_shadow(f, g, mains)
    return g


def add_stroke(f, base):
    g = f.get(ord(base))
    top, bottom = rows_of(g)
    mid = (top + bottom) // 2 - (1 if base == "L" else 0)
    run = [x for x, p in enumerate(g[mid]) if p not in (T, SH)]
    stem = [x for x in run if x - run[0] < max(2, f.w // 5)]
    sx = int(round((stem[0] + stem[-1]) / 2.0))
    colour = max(set(p for row in g for p in row if p not in (T, SH)), key=lambda q: sum(row.count(q) for row in g))
    thick = max(1, int(round(f.h / 14.0)))
    reach = max(1, len(stem)) + max(1, f.w // 12)
    mains = []
    for t in range(-reach, reach + thick + 1):
        for k in range(thick):
            x, y = sx + t, mid - (t * 2) // 3 + k
            if 0 <= x < f.w and top <= y <= bottom:
                g[y][x] = colour
                mains.append((x, y, colour))
    with_shadow(f, g, mains)
    return g


def make(f):
    if f.name == "small":
        for (code, base, what) in LETTERS:
            rows = SMALL["z." if what == "dot" else base.lower()]
            f.put(code, [[T if ch == "." else int(ch) for ch in row] for row in rows])
        return
    low = mark_above(f, 0xa2, ord("o"))                 # the acute of the small o
    cap = low                                           # capitals: same mark, the letter gives up rows
    dot = dot_of_i(f)
    for (code, base, what) in LETTERS:
        capital = base.isupper()
        if what == "acute":
            g = add_above(f, base, cap if capital else low, capital) if low else f.get(ord(base))
        elif what == "dot":
            g = add_above(f, base, dot or low, capital) if (dot or low) else f.get(ord(base))
        elif what == "ogonek":
            g = add_ogonek(f, base)
        else:
            g = add_stroke(f, base)
        f.put(code, g)


def main():
    os.makedirs(DST, exist_ok=True)
    sheet = sys.argv[sys.argv.index("--sheet") + 1] if "--sheet" in sys.argv else None
    strips = []
    for (name, w, h) in FONTS:
        f = Font(name, w, h)
        make(f)
        f.im.save(os.path.join(DST, name + ".png"), transparency=f.im.info.get("transparency", T))
        print(name, "->", os.path.join(DST, name + ".png"))
        if sheet:
            z = max(1, 56 // h)
            codes = [c for (c, _b, _w) in LETTERS] + [0xa2] + [ord(c) for c in "aeoEZl"]
            strip = Image.new("RGB", (len(codes) * (w + 1) * z, h * z), (40, 40, 60))
            pal = f.im.getpalette()
            for i, c in enumerate(codes):
                x0, y0 = f.origin(c)
                for y in range(h):
                    for x in range(w):
                        p = f.px[x0 + x, y0 + y]
                        if p != T:
                            col = (255, 220, 60) if p != SH else (0, 0, 0)
                            for yy in range(z):
                                for xx in range(z):
                                    strip.putpixel(((i * (w + 1) + x) * z + xx, y * z + yy), col)
            strips.append(strip)
    if sheet:
        out = Image.new("RGB", (max(s.width for s in strips), sum(s.height + 8 for s in strips)), (40, 40, 60))
        y = 0
        for s in strips:
            out.paste(s, (0, y))
            y += s.height + 8
        out.save(sheet)


if __name__ == "__main__":
    main()
