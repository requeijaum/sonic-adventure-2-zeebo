#!/usr/bin/env python3
"""Run one case of the SH-4 oracle: the Dreamcast build's SH-4 code under qemu against the Zeebo's C body on the host.

    python3 ports/zeebo/tests/sh4/oracle.py CASE [--remote HOST] [--remote-root DIR]

CASE is cases/CASE.c. Its header comment names `sh4:` objects (the Dreamcast build's, from build/dc on the machine that
built it), `zeebo:` sources (ports/zeebo/src), and `ulps:` (how far a float tag, one named f_*, may differ in units
in the last place; a tag named a_* is an integer that may differ by `aunits:`; other tags must match exactly). The SH-4 side runs on REMOTE (default the Ryzen, which has
tools/sh-elf, qemu-system-sh4 and build/dc); the host side builds and runs here. Exit 0 where every tag agrees.

What this can and can't check. The distro's qemu runs SH-4 integer and FPU code well enough for most of the asm, but
FIPR and FTRV are wrong in it (found 08/12/2026): FIPR sums fr[m+i]*fr[n+i] with m and n the vector numbers instead of
fr[4m+i]*fr[4n+i], FTRV works on FV0 whatever its operand, and both are illegal at FPSCR.PR=0. qemu-fipr.patch fixes
them and build_qemu.sh builds that qemu: the cases that use FIPR/FTRV need it (oracle.py runs it from
~/projects/sa2-zeebo-stuff/qemu-src on the remote, or QEMU=). The harness runs the sh7785 CPU model, the only
ones with FSRRA/FSCA. Still: (2) The SH-4 side rounds toward zero (the Dreamcast's FPSCR, 0x00040001) where the host rounds to
nearest, so a float tag may differ by an ulp or two: set `ulps:`. Case inputs come from rndf, on a 1/64 grid, so both
sides start from the same bits. The harness clears SR.BL first: qemu resets the CPU on any exception while it is set.
"""
import argparse
import os
import re
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))


def header(path):
    text = open(path).read()
    meta = {"sh4": [], "zeebo": [], "ulps": "0", "aunits": "0", "tag": []}
    for key in meta:
        for m in re.finditer(r"^ \* %s:\s*(.+?)\s*(?:\*/)?$" % key, text, re.M):
            if key in ("ulps", "aunits"):
                meta[key] = m.group(1)
            elif key == "tag":
                meta[key].append(m.group(1))
            else:
                meta[key] += m.group(1).split()
    return meta


def host_run(case, meta, tmp):
    gcc = subprocess.run(["gcc", "-print-file-name=include"], capture_output=True, text=True).stdout.strip()
    flags = ["-O1", "-w", "-DZEEBO", "-DDREAMCAST", "-DNONMATCHING", "-DNDEBUG", "-ffreestanding", "-nostdinc",
             "-fno-strict-aliasing", "-fpack-struct=4", "-I" + gcc, "-Iports/zeebo/include", "-isystem", "tools/sh4zam/include",
             "-include", "ports/zeebo/include/zeebo_prelude.h", "-Isdk/include", "-Isrc", "-Imodules", "-I."]
    objs = []
    sw = [os.path.join("tools/sh4zam/source", f) for f in ("shz_version.c",)]
    swdir = "tools/sh4zam/source/sw"
    sw += [os.path.join(swdir, f) for f in sorted(os.listdir(os.path.join(ROOT, swdir))) if f.endswith(".c")]
    for i, src in enumerate(meta["zeebo"] + sw):
        o = os.path.join(tmp, "z%d.o" % i)
        subprocess.run(["gcc", "-c", "-o", o, src] + flags, cwd=ROOT, check=True)
        objs.append(o)
    plat = ["gcc", "-O1", "-w", "-no-pie", "-I" + os.path.join(HERE), "-I" + os.path.join(ROOT, "ports/zeebo/include"),
            "-isystem", os.path.join(ROOT, "tools/sh4zam/include"), "-o", os.path.join(tmp, "host"),
            os.path.join(HERE, "platform_host.c"), case] + objs + ["-lm"]
    subprocess.run(plat, cwd=ROOT, check=True)
    return subprocess.run([os.path.join(tmp, "host")], capture_output=True, text=True, check=True).stdout


def sh4_run(case, meta, remote, rroot):
    subprocess.run(["ssh", remote, "mkdir -p %s/ports/zeebo/tests" % rroot], check=True)
    subprocess.run(["rsync", "-a", HERE, "%s:%s/ports/zeebo/tests/" % (remote, rroot)], check=True)
    rel = os.path.relpath(case, ROOT)
    cmd = "cd %s && QEMU=${QEMU:-$HOME/projects/sa2-zeebo-stuff/qemu-src/qemu-10.2.1/build/qemu-system-sh4} sh ports/zeebo/tests/sh4/run.sh ports/zeebo/tests/sh4/platform_sh4.c %s -- %s" % (
        rroot, rel, " ".join(meta["sh4"]))
    r = subprocess.run(["ssh", remote, cmd], capture_output=True, text=True)
    if r.returncode:
        sys.exit("sh4 side failed (%d):\n%s%s" % (r.returncode, r.stdout[-1500:], r.stderr[-1500:]))
    return r.stdout


def sx(u):
    return u - (1 << 32) if u & 0x80000000 else u


def ulps(a, b):
    def key(u):
        return u if u < 0x80000000 else 0x80000000 - u
    return abs(key(a) - key(b))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("case")
    ap.add_argument("--remote", default="192.168.1.62")
    ap.add_argument("--remote-root", default="/mnt/200GB/sonic-adventure-2-zeebo")
    a = ap.parse_args()
    case = os.path.join(HERE, "cases", a.case + ".c")
    meta = header(case)
    with tempfile.TemporaryDirectory() as tmp:
        host = host_run(case, meta, tmp).split("\n")
    sh4 = sh4_run(case, meta, a.remote, a.remote_root).split("\n")
    host = [l for l in host if l]
    sh4 = [l for l in sh4 if l]
    if "DONE" not in sh4:
        print("SH-4 side did not finish; got %d lines:\n%s" % (len(sh4), "\n".join(sh4[-5:])))
        return 2
    tol = int(meta["ulps"].split()[0])
    # " * tag: f_name ulps=N abs=X": a float tag with its own ulps allowance, or one that also passes where the values are within
    # X of each other (a sum that cancels to near 0 has no meaningful ulps; X is an allowance of the terms' size)
    over = {}
    for spec in meta["tag"]:
        w = spec.split()
        over[w[0]] = dict(kv.split("=") for kv in w[1:])
    bad = 0
    if len(host) != len(sh4):
        print("line counts differ: host %d, sh4 %d" % (len(host), len(sh4)))
        bad += 1
    shown = 0
    worst = 0
    for n, (h, s) in enumerate(zip(host, sh4)):
        if h == s:
            continue
        if h.split()[0].startswith("f_"):
            worst = max(worst, ulps(int(h.split()[1], 16), int(s.split()[1], 16)))
        if len(h.split()) != 2 or len(s.split()) != 2:   # a stream that lost step with the other (one side's "DONE" line)
            bad += 1
            continue
        ht, hv = h.split()
        st, sv = s.split()
        ot = over.get(ht, {})
        ok = ht == st and ht.startswith("f_") and ulps(int(hv, 16), int(sv, 16)) <= int(ot.get("ulps", tol))
        if not ok and ht == st and "abs" in ot:
            fh = struct.unpack("<f", struct.pack("<I", int(hv, 16)))[0]
            fs = struct.unpack("<f", struct.pack("<I", int(sv, 16)))[0]
            ok = abs(fh - fs) <= float(ot["abs"])
        if ht == st and ht.startswith("a_"):
            ok = abs(sx(int(hv, 16)) - sx(int(sv, 16))) <= int(meta["aunits"].split()[0])
        if not ok:
            bad += 1
            if shown < 8:
                print("line %d: host %s | sh4 %s" % (n, h, s))
                shown += 1
    print("%s: %d values, %d differences (ulps<=%d, largest float gap %d)" % (a.case, len(host) - 1, bad, tol, worst))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
