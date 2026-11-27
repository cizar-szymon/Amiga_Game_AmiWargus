"""List the msgids of a .po file, one per line as a Python string literal (for writing a translation).
Usage: python tools/po_ids.py FILE.po"""
import io
import sys


def parse(path):
    entries, cur, key = [], None, None
    for line in io.open(path, encoding="utf-8"):
        line = line.rstrip("\n")
        if line.startswith("msgid "):
            cur = {"id": "", "str": ""}
            entries.append(cur)
            key = "id"
            cur[key] += eval(line[6:])
        elif line.startswith("msgstr "):
            key = "str"
            cur[key] += eval(line[7:])
        elif line.startswith('"') and cur is not None:
            cur[key] += eval(line)
        elif not line.strip():
            key = None
    return entries


if __name__ == "__main__":
    for e in parse(sys.argv[1]):
        if e["id"]:
            print(repr(e["id"]))
