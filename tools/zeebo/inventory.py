#!/usr/bin/env python3
"""Inventory of the disc's files by category, stage and language, for sizing a Zeebo port.

    build/gdi list orig/disc.gdi | python3 tools/zeebo/inventory.py [--json OUT] [--md OUT]
    python3 tools/zeebo/inventory.py LISTFILE

Input rows are "SIZE PATH", as `gdi list` prints them. Reads nothing from the disc.
Categories, from the file's extension and name:

    audio   .ADX .AFS            video  .SFD .M1V
    model   *.PRS that is not a texture, text or camera file
    texture .PVR .PVM .PVP, *TEX*.PRS, LANDTX*.PRS, BGTEX*.PRS
    text    TEXT_*, MCWARN_*, MISSION*, EVMES*, MH??.PRS ... (language files)
    data    .BIN .SCR .MLT .DAT .MPB .INI .DPS and the rest
"""
import collections
import json
import os
import re
import sys

LANG = {"E": "en", "F": "fr", "G": "de", "S": "es", "J": "ja"}
TEX = re.compile(r"(TEX|TEXTURE|TEXLIST|LANDTX|BGTEX|OBJTEX)", re.I)
TXT = re.compile(r"(^TEXT_|^MCWARN_|^MISSION[EFGJS]|^EVMES|^MH[NS][EFGJS]\.PRS|^EH[NS][EFGJS]\.PRS|_[EFGJS]\.PRS$)", re.I)
STAGE = re.compile(r"(?:^|[^0-9])(STG|SET|LANDTX|BGTEX|OBJTEX_STG|STG_TITLE)(\d\d)", re.I)
EVENT = re.compile(r"^E(\d{4})", re.I)


def category(path):
    base = os.path.basename(path).upper()
    ext = os.path.splitext(base)[1]
    if ext in (".ADX", ".AFS"):
        return "audio"
    if ext in (".SFD", ".M1V"):
        return "video"
    if ext in (".PVR", ".PVM", ".PVP"):
        return "texture"
    if ext == ".PRS":
        if TXT.search(base):
            return "text"
        if TEX.search(base):
            return "texture"
        return "model"
    return "data"


def group(path):
    base = os.path.basename(path).upper()
    m = STAGE.search(base)
    if m:
        return "stage%s" % m.group(2)
    m = EVENT.match(base)
    if m:
        return "event"
    if "/EVENT" in path.upper() or base.startswith("EVENT"):
        return "event"
    if "CHAO" in base or base.startswith(("AL_", "C_")):
        return "chao"
    if base.startswith(("BOSS", "TN_")):
        return "boss/title"
    return "other"


def language(path):
    base = os.path.splitext(os.path.basename(path).upper())[0]
    m = re.search(r"_([EFGJS])$", base)
    if m and (path.upper().endswith((".AFS", ".PRS", ".ADX"))):
        return LANG[m.group(1)]
    return "-"


def main(argv):
    out_json = out_md = None
    src = []
    it = iter(argv)
    for a in it:
        if a == "--json":
            out_json = next(it)
        elif a == "--md":
            out_md = next(it)
        else:
            src.append(a)
    lines = open(src[0], encoding="utf-8", errors="replace") if src else sys.stdin
    rows = []
    for line in lines:
        line = line.strip()
        if not line:
            continue
        size, path = line.split(None, 1)
        rows.append((int(size), path))
    cat = collections.defaultdict(lambda: [0, 0])
    grp = collections.defaultdict(lambda: collections.defaultdict(int))
    lang = collections.defaultdict(lambda: [0, 0])
    for size, path in rows:
        c = category(path)
        cat[c][0] += 1
        cat[c][1] += size
        grp[group(path)][c] += size
        l = language(path)
        if l != "-":
            lang[l][0] += 1
            lang[l][1] += size
    total = sum(s for s, _ in rows)
    mib = lambda n: n / 2 ** 20
    md = ["# SA2 disc inventory", "", "files: %d, %.1f MiB" % (len(rows), mib(total)), ""]
    md += ["| category | files | MiB | % |", "|---|---:|---:|---:|"]
    for c, (n, s) in sorted(cat.items(), key=lambda x: -x[1][1]):
        md.append("| %s | %d | %.1f | %.1f |" % (c, n, mib(s), 100.0 * s / total))
    md += ["", "| language by name suffix only (_E/_F/_G/_S/_J) | files | MiB |", "|---|---:|---:|"]
    for l, (n, s) in sorted(lang.items()):
        md.append("| %s | %d | %.1f |" % (l, n, mib(s)))
    md += ["", "| group | total MiB | " + " | ".join(sorted(cat)) + " |", "|---|---:|" + "---:|" * len(cat)]
    for g, d in sorted(grp.items(), key=lambda x: -sum(x[1].values())):
        md.append("| %s | %.1f | %s |" % (g, mib(sum(d.values())), " | ".join("%.1f" % mib(d.get(c, 0)) for c in sorted(cat))))
    text = "\n".join(md) + "\n"
    if out_md:
        open(out_md, "w", encoding="utf-8").write(text)
    else:
        sys.stdout.write(text)
    if out_json:
        json.dump({"files": len(rows), "bytes": total,
                   "category": {k: {"files": v[0], "bytes": v[1]} for k, v in cat.items()},
                   "language": {k: {"files": v[0], "bytes": v[1]} for k, v in lang.items()},
                   "group": {g: dict(d) for g, d in grp.items()}},
                  open(out_json, "w"), indent=1, sort_keys=True)


if __name__ == "__main__":
    main(sys.argv[1:])
