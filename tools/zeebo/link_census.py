#!/usr/bin/env python3
"""Which symbols the resident program (1ST_READ.BIN) still lacks for an ARM link.

    SA2_OBJ=<dir> python3 tools/zeebo/link_census.py OBJ_DIR [OUT.md]

OBJ_DIR is the object directory arm_census.py wrote (SA2_OBJ). The resident's sources are the .c
files config/1st_read/splits.txt names, plus ports/zeebo/src, the engine/dc files of ports/zeebo/engine_dc.txt and
SH4ZAM's software back end (tools/sh4zam/source, not the sh4 directory). Prints the unresolved names by group
and, with OUT.md, writes docs/zeebo/LINK-CENSUS.md-style tables. nm over the objects only: no
link happens, and a name defined twice is not detected.
"""
import collections
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GROUPS = [
    ("libgcc (soft-float)", r"__aeabi"),
    ("linker script", r"_[A-Z0-9_]+_(BGN|END|ROM)$|_(START|END|SIZE)_"),
    ("Kamui", r"(km|kmi)[A-Z]"),
    ("Ninja (asm de desenho/luz)", r"nj"),
    ("SDK sistema/som/video", r"(sy|bu|gd|pd|mw|sj|SFD|sd|ADXT|ADXF|MPVA|DCTAFZ|UTY|MWD|kb)"),
    ("libc/libm", r"(memcpy|memset|memmove|memcmp|strlen|strcpy|strcmp|setjmp|longjmp|sqrtf|sinf|cosf|tanf|fabsf|floorf|ceilf|atan|acos|asin|pow|exp|log|fmod|modf|abs|labs|malloc|free|printf|sprintf)"),
]


def group(name):
    for g, rx in GROUPS:
        if re.match(rx, name):
            return g
    return "jogo (asm .src e dados do tree)"


def resident_sources():
    out = set()
    for line in open(os.path.join(ROOT, "config/1st_read/splits.txt")):
        f = line.split()
        if len(f) == 4 and not line.lstrip().startswith("#"):
            out.add(f[0])
    return sorted(out)


def main(argv):
    objdir = argv[0]
    srcs = resident_sources()
    skip = set()
    for name in ("replaced.txt", "replaced_gen.txt", "hw_stubbed.txt"):
        rep = os.path.join(ROOT, "ports/zeebo", name)
        if os.path.exists(rep):
            skip |= {l.strip() for l in open(rep) if l.strip() and not l.startswith("#")}
    srcs = [x for x in srcs if x not in skip]
    objs, noobj = [], []
    for s in srcs:
        if not s.endswith(".c"):
            continue
        o = os.path.join(objdir, s[:-2] + ".o")
        (objs if os.path.exists(o) else noobj).append(o if os.path.exists(o) else s)
    for d, _, fs in os.walk(os.path.join(ROOT, "ports/zeebo/src")):
        for f in fs:
            o = os.path.join(objdir, os.path.relpath(os.path.join(d, f), ROOT)[:-2] + ".o")
            if os.path.exists(o):
                objs.append(o)
    eng = os.path.join(ROOT, "ports/zeebo/engine_dc.txt")
    extra = [l.strip() for l in open(eng) if l.strip() and not l.startswith("#")] if os.path.exists(eng) else []
    for rel in extra + [os.path.relpath(os.path.join(d, f), ROOT)
                        for d, _, fs in os.walk(os.path.join(ROOT, "tools/sh4zam/source")) for f in fs
                        if f.endswith(".c") and not f.endswith(".inc.c") and not d.endswith("/source/sh4")]:
        o = os.path.join(objdir, rel[:-2] + ".o")
        if os.path.exists(o):
            objs.append(o)
    for d, _, fs in os.walk(os.path.join(ROOT, "ports/zeebo/src")):  # the ARM assembly files
        for f in fs:
            if f.endswith(".S"):
                o = os.path.join(objdir, "ports/zeebo/src", f[:-2] + "_S.o")
                os.makedirs(os.path.dirname(o), exist_ok=True)
                subprocess.run(["arm-none-eabi-gcc", "-mcpu=arm1136j-s", "-mfloat-abi=soft", "-c", "-o", o, os.path.join(d, f)],
                               check=True)
                objs.append(o)
    objs = list(dict.fromkeys(objs))   # a .S and a .c of one name map to one .o
    open(os.path.join(objdir, "resident_objs.txt"), "w").write("\n".join(objs) + "\n")
    out = subprocess.run(["arm-none-eabi-nm", "-A"] + objs, capture_output=True, text=True).stdout
    defined, undef = set(), collections.defaultdict(set)
    for line in out.splitlines():
        m = re.match(r"(.*?\.o):(?:[0-9a-f]{8} )?(.) (\S+)$", line) or re.match(r"(.*?\.o):\s+(U) (\S+)$", line)
        if not m:
            continue
        f, t, n = m.groups()
        if t == "U":
            undef[n].add(f)
        elif t.isupper() or t in "tdbrw":
            defined.add(n)
    # a real partial link finds what nm cannot: a name defined twice
    ld = subprocess.run(["arm-none-eabi-ld", "-r", "-o", "/dev/null"] + objs, capture_output=True, text=True)
    dup = sorted(set(re.findall(r"multiple definition of `([^']+)'", ld.stderr)))
    print("defined twice: %d%s" % (len(dup), (" (" + ", ".join(dup[:25]) + (", ..." if len(dup) > 25 else "") + ")") if dup else ""))
    miss = sorted(n for n in undef if n not in defined)
    by = collections.defaultdict(list)
    for n in miss:
        by[group(n)].append(n)
    nc = sum(1 for s in srcs if s.endswith(".c"))
    print("resident: %d .c sources, %d objects, %d without object, %d other sources (.src)" % (
        nc, len(objs), len(noobj), len(srcs) - nc))
    print("defined %d, unresolved %d" % (len(defined), len(miss)))
    for g, v in sorted(by.items(), key=lambda kv: -len(kv[1])):
        print("  %-34s %d" % (g, len(v)))
    if len(argv) > 1:
        md = ["# Censo de símbolos do residente (1ST_READ) para ARM", "",
              "Gerado por `tools/zeebo/link_census.py` sobre os objetos de `arm_census.py` (`nm`, sem link). Fontes: os `.c` de",
              "`config/1st_read/splits.txt` mais `ports/zeebo/src`.", "",
              "%d fontes `.c` (%d com objeto, %d sem: falham ou foram substituídas), %d fontes que não são `.c` (`.src`)." % (
                  nc, len(objs), len(noobj), len(srcs) - nc),
              "**%d nomes sem definição.**" % len(miss), "", "| grupo | nomes |", "|---|---:|"]
        for g, v in sorted(by.items(), key=lambda kv: -len(kv[1])):
            md.append("| %s | %d |" % (g, len(v)))
        for g, v in sorted(by.items(), key=lambda kv: -len(kv[1])):
            md += ["", "## " + g, "", ", ".join("`%s`" % n for n in v)]
        open(argv[1], "w", encoding="utf-8").write("\n".join(md) + "\n")
    json.dump(miss, open(os.path.join(objdir, "resident_unresolved.json"), "w"))


if __name__ == "__main__":
    main(sys.argv[1:])
