#!/usr/bin/env python3
"""Census of the PVRT textures in decompressed texture archives (PVM bodies).

    python3 tools/zeebo/textures.py DIR

DIR holds archives that build/prskit decompressed (*.PRS.dec or *.dec). Scans each for the
PVRT tag and reads pixel format, data format and size. Prints the texture count, the
bytes as stored, the memory they take decoded to 16 bpp (a mip chain adds 1/3), the
common formats and sizes, and the stages' and events' working sets.
"""
import collections
import os
import re
import struct
import sys

DF = {1: "twid", 2: "twid+mip", 3: "vq", 4: "vq+mip", 5: "pal4", 6: "pal4+mip", 7: "pal8",
      8: "pal8+mip", 9: "rect", 10: "rect+mip", 11: "stride", 13: "twid-rect", 14: "bmp",
      15: "bmp-rect", 16: "smallvq", 17: "smallvq+mip", 18: "twid+mip-alt", 19: "twid-alt"}
PF = {0: "ARGB1555", 1: "RGB565", 2: "ARGB4444", 3: "YUV422", 4: "BUMP", 5: "PAL4", 6: "PAL8"}
MIP = (2, 4, 6, 8, 10, 17, 18)


def scan(path):
    data = open(path, "rb").read()
    n = raw = 0
    mem = 0.0
    fmts = collections.Counter()
    sizes = collections.Counter()
    i = 0
    while True:
        i = data.find(b"PVRT", i)
        if i < 0:
            break
        length = struct.unpack("<I", data[i + 4:i + 8])[0]
        pf, df = data[i + 8], data[i + 9]
        w, h = struct.unpack("<HH", data[i + 12:i + 16])
        if not (0 < w <= 2048 and 0 < h <= 2048):
            i += 4
            continue
        n += 1
        raw += length + 8
        mem += w * h * 2 * (4 / 3 if df in MIP else 1)
        fmts[(PF.get(pf, pf), DF.get(df, df))] += 1
        sizes[(w, h)] += 1
        i += 8 + length
    return n, raw, mem, fmts, sizes


def main(root):
    per = {}
    fmts = collections.Counter()
    sizes = collections.Counter()
    for name in sorted(os.listdir(root)):
        n, raw, mem, f, s = scan(os.path.join(root, name))
        per[name] = (n, raw, mem)
        fmts.update(f)
        sizes.update(s)
    mib = lambda b: b / 2 ** 20
    print("archives", len(per), "textures", sum(v[0] for v in per.values()),
          "stored MiB %.1f" % mib(sum(v[1] for v in per.values())),
          "decoded 16bpp MiB %.1f" % mib(sum(v[2] for v in per.values())))
    print("formats:", fmts.most_common(10))
    print("sizes:", sizes.most_common(8))
    stage = collections.defaultdict(lambda: [0, 0.0])
    for name, (n, raw, mem) in per.items():
        m = re.search(r"(?:LANDTX|OBJTEX_STG|BGTEX)(\d\d)", name.upper())
        if m:
            stage[m.group(1)][0] += n
            stage[m.group(1)][1] += mem
    rows = sorted(((v[1], k, v[0]) for k, v in stage.items()), reverse=True)
    print("stages", len(rows), "median %.1f MiB" % mib(rows[len(rows) // 2][0]))
    for mem, k, n in rows[:8]:
        print("  stg%s %.1f MiB %d tex" % (k, mib(mem), n))
    events = sorted(((v[2], k, v[0]) for k, v in per.items() if k.upper().startswith("E0")), reverse=True)
    for mem, k, n in events[:6]:
        print("  %s %.1f MiB %d tex" % (k, mib(mem), n))


if __name__ == "__main__":
    main(sys.argv[1])
