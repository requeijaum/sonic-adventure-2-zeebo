#!/usr/bin/env python3
"""count_parse.py OUT: per class, executed instructions per call inside the helper code (pc outside the test program), old vs new."""
import re, sys, collections
O = sys.argv[1]
import importlib.util
CLASSES = []
src = open("sf_count.c").read()
for m in re.finditer(r'\{ "([^"]+)", (\w+), (\w+) \}', src):
    CLASSES.append(m.group(1))

def run(v):
    nm = {}
    for l in open("%s/c_%s.nm" % (O, v)):
        p = l.split()
        if len(p) == 3:
            nm[p[2]] = int(p[0], 16)
    marks = {nm["mark_%d" % k]: k for k in range(len(CLASSES)) if ("mark_%d" % k) in nm}
    mark_range = {}
    end = nm["sf_test_end"]
    cur = None
    counts = collections.Counter()
    rx = re.compile(r"^Trace \d+: 0x[0-9a-f]+ \[[0-9a-f]+/([0-9a-f]+)/")
    seen = collections.Counter()
    for l in open("%s/c_%s.log" % (O, v)):
        m = rx.match(l)
        if not m:
            continue
        pc = int(m.group(1), 16)
        if pc in marks:
            k = marks[pc]
            seen[k] += 1
            cur = k if seen[k] == 1 else None
            continue
        if cur is not None and not (0x10000 <= pc < end):
            counts[cur] += 1
    return counts

old, new = run("old"), run("new")
print("%-56s %8s %8s %8s" % ("class (64 calls each)", "libgcc", "new", "change"))
for k, name in enumerate(CLASSES):
    o, n = old[k] / 64.0, new[k] / 64.0
    print("%-56s %8.1f %8.1f %7.0f%%" % (name, o, n, (n / o - 1) * 100 if o else 0))
