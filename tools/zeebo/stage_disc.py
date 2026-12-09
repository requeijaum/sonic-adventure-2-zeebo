#!/usr/bin/env python3
"""Lay the disc's files out for the Zeebo build to read: the tree of an extraction (build/gdi extract), every path component in
lower case (BREW's file system is case sensitive, the disc's names are not; zfile_zeebo.c tries the name as asked, then lower
case). Hard links where the file system allows, copies otherwise. The disc is your own: nothing here goes into git.

    python3 tools/zeebo/stage_disc.py EXTRACTED_DISC DEST [DIR ...]

With DIR names only those top-level directories (and no loose root files) are staged: SONIC2 is where the game reads from.
"""
import os, shutil, sys

src, dst = sys.argv[1], sys.argv[2]
only = {d.lower() for d in sys.argv[3:]}
n = 0
for dp, _, fs in os.walk(src):
    rel = os.path.relpath(dp, src)
    top = rel.split(os.sep)[0].lower() if rel != "." else ""
    if only and top not in only:
        continue
    out = os.path.join(dst, *[p.lower() for p in rel.split(os.sep) if p != "."])
    os.makedirs(out, exist_ok=True)
    for f in fs:
        d = os.path.join(out, f.split(";")[0].lower())
        if os.path.exists(d):
            continue
        try:
            os.link(os.path.join(dp, f), d)
        except OSError:
            shutil.copy2(os.path.join(dp, f), d)
        n += 1
print("%d files staged in %s" % (n, dst))
