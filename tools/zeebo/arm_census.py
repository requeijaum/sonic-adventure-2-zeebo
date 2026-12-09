#!/usr/bin/env python3
"""Syntax census of the tree's C for the Zeebo's ARM1136 (soft float, no VFP).

    python3 tools/zeebo/arm_census.py OUT.json [-j N] [-D NAME ...] [--no-nonmatching]

If SA2_GEN names a copy of build/gen (from a disc build), each source also searches its
bodies there.
SA2_PRELUDE=ports/zeebo/include/zeebo_prelude.h force-includes the ARM stand-ins for the SH-4
intrinsics (and puts tools/sh4zam/include on the system path).
SA2_OBJ=DIR compiles each source to DIR/<path>.o (-O0) for the symbol census (nm).
ports/zeebo/replaced.txt names sources left out for a C body in ports/zeebo/src.
Runs `arm-none-eabi-gcc -fsyntax-only` on every .c under src/, modules/ and sdk/ with the
route's include directories (config/compilers.mk: sdk/include, src, modules, .) and records,
for each file, whether it parses and its first error. Nothing is written into the tree.
This measures the porting surface, it does not build anything.
"""
import json
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CC = "arm-none-eabi-gcc"


def flags(defs, nonmatching):
    inc = subprocess.run([CC, "-print-file-name=include"], capture_output=True, text=True).stdout.strip()
    f = ["-fsyntax-only", "-mcpu=arm1136j-s", "-mfloat-abi=soft", "-std=gnu17", "-ffreestanding",
         "-nostdinc", "-idirafter", inc, "-fpack-struct=4", "-fno-strict-aliasing", "-fwrapv",
         "-w", "-fmax-errors=3", "-DNDEBUG"]
    f.append("-DZEEBO")
    if os.environ.get("SA2_PRELUDE"):
        f.append("-Iports/zeebo/include")  # first: the shadow headers win over sdk/include's
        defs = defs + ["DREAMCAST"]  # the console-port path of the tree, with ZEEBO's overrides
    if nonmatching:
        f.append("-DNONMATCHING")
    f += ["-D" + d for d in defs]
    if os.environ.get("SA2_PRELUDE"):
        f += ["-isystem", "tools/sh4zam/include", "-include", os.environ["SA2_PRELUDE"]]
    for i in ("sdk/include", "src", "modules", "."):
        f.append("-I" + i)
    return f


def sources():
    out = []
    for top in ("src", "modules", "sdk", "engine/dc"):
        for d, _, fs in os.walk(os.path.join(ROOT, top)):
            out += [os.path.relpath(os.path.join(d, x), ROOT) for x in fs if x.endswith(".c")]
    if os.environ.get("SA2_PRELUDE"):  # SH4ZAM's software back end, the library the ARM link needs
        for sub in ("tools/sh4zam/source", "tools/sh4zam/source/sw"):
            d = os.path.join(ROOT, sub)
            if os.path.isdir(d):
                out += [os.path.join(sub, x) for x in sorted(os.listdir(d)) if x.endswith(".c") and not x.endswith(".inc.c")]
    skip = set()
    for name in ("replaced.txt", "replaced_gen.txt", "hw_stubbed.txt"):
        rep = os.path.join(ROOT, "ports/zeebo", name)
        if os.path.exists(rep):
            skip |= {l.strip() for l in open(rep) if l.strip() and not l.startswith("#")}
    if skip:
        out = [o for o in out if o not in skip]
        for d, _, fs in os.walk(os.path.join(ROOT, "ports/zeebo/src")):
            out += [os.path.relpath(os.path.join(d, x), ROOT) for x in fs if x.endswith(".c")]
    return sorted(out)


def classify(msg):
    if "No such file" in msg:
        return "header ausente"
    if "inline_asm" in msg or "asm" in msg.lower() and "error" in msg:
        return "asm"
    if "unknown type name" in msg:
        return "tipo desconhecido"
    if "undeclared" in msg:
        return "identificador nao declarado"
    if "conflicting types" in msg or "redefinition" in msg:
        return "conflito/redefinicao"
    if "#error" in msg:
        return "#error"
    return "outro"


def gen_roots(path, gen):
    """the generated bodies' directories a source may include from (build/gen/...): beside it,
    one named for it, the same two under variants/, and the three top directories"""
    d, stem = os.path.dirname(path), os.path.splitext(path)[0]
    cands = [d, stem, os.path.join("variants", d), os.path.join("variants", stem), "modules", "src", "sdk"]
    return ["-I" + os.path.join(gen, c) for c in cands if os.path.isdir(os.path.join(gen, c))]


def run(args):
    path, fl = args
    gen = os.environ.get("SA2_GEN")
    extra = gen_roots(path, gen) if gen else []
    obj = os.environ.get("SA2_OBJ")
    if obj:  # compile to objects (-O0) instead of only parsing, for the symbol census
        o = os.path.join(obj, path[:-2] + ".o")
        os.makedirs(os.path.dirname(o), exist_ok=True)
        fl = [x for x in fl if x != "-fsyntax-only"] + ["-c"] + os.environ.get("SA2_OPT", "-O0").split() + ["-o", o]
    p = subprocess.run([CC] + fl + extra + [path], cwd=ROOT, capture_output=True, text=True)
    err = [l for l in p.stderr.splitlines() if "error" in l or "fatal" in l]
    first = err[0] if err else ""
    return dict(file=path, ok=p.returncode == 0, first=first[:200], kind=classify(first) if err else "")


def main(argv):
    out = argv[0]
    j = int(argv[argv.index("-j") + 1]) if "-j" in argv else 4
    defs = [argv[i + 1] for i, a in enumerate(argv) if a == "-D"]
    fl = flags(defs, "--no-nonmatching" not in argv)
    srcs = sources()
    with ThreadPoolExecutor(j) as ex:
        rows = list(ex.map(run, [(s, fl) for s in srcs]))
    json.dump(rows, open(out, "w"), indent=1)
    ok = sum(r["ok"] for r in rows)
    print("files %d  ok %d  fail %d" % (len(rows), ok, len(rows) - ok))
    from collections import Counter
    c = Counter(r["kind"] for r in rows if not r["ok"])
    for k, n in c.most_common():
        print("  %-30s %d" % (k, n))
    m = Counter(re.sub(r".*fatal error: (\S+):.*", r"\1", r["first"]) for r in rows if r["kind"] == "header ausente")
    for k, n in m.most_common(8):
        print("  header", k, n)


if __name__ == "__main__":
    main(sys.argv[1:])
