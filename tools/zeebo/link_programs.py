#!/usr/bin/env python3
"""The game's programs (the overlays the Dreamcast loads from SONIC2/*.PRS: a stage, a menu, the title...) as ARM objects the
resident links in. Each program is the objects of its config/<name>/splits.txt, linked together (ld -r) so that its own
references are settled, then every global it defines is made local (the same names repeat from program to program: 570 of
them), save its head. The head (the program_overlay/stage_overlay struct of modules/<name>/head.c) is renamed
zprog_<name>_head. Its .data and .bss go into sections of their own (zp_<name>_data, zp_<name>_bss), so that a program's
statics can be put back as the file would have loaded them.

    python3 tools/zeebo/link_programs.py OBJ_DIR OUT_DIR ports/zeebo/src/programs_zeebo.c

What a program leaves undefined must be the resident's: the report names each program's names that no object defines.
"""
import os, re, subprocess, sys, collections

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
obj_dir, out_dir, reg = sys.argv[1:4]
RAM_AREAS = 0x300000   # below it the Dreamcast keeps its resident program (1ST_READ): its names are functions, the resident's
os.makedirs(out_dir, exist_ok=True)
NM, LD, OC = "arm-none-eabi-nm", "arm-none-eabi-ld", "arm-none-eabi-objcopy"

def nm(args):
    return subprocess.run([NM] + args, capture_output=True, text=True).stdout.splitlines()

resident = set()
objs = [l.strip() for l in open(os.path.join(obj_dir, "resident_objs.txt")) if l.strip()]
for l in nm(["--defined-only", "-g"] + objs):
    f = l.split()
    if len(f) == 3:
        resident.add(f[2])

merged_of, defined_of, undef_of, info = {}, {}, {}, {}
for p in sorted(os.listdir(os.path.join(ROOT, "config"))):
    sp = os.path.join(ROOT, "config", p, "splits.txt")
    if p == "1st_read" or not os.path.exists(sp):
        continue
    file_name, srcs = None, []
    for line in open(sp):
        f = line.split()
        if len(f) >= 2 and f[0] == "file":
            file_name = os.path.basename(f[1])
        elif f and f[0].endswith(".c"):
            srcs.append(f[0])
    objl = [os.path.join(obj_dir, s[:-2] + ".o") for s in dict.fromkeys(srcs)]   # a source repeats for each of its sections
    missing = [o for o in objl if not os.path.exists(o)]
    objl = [o for o in objl if os.path.exists(o)]
    script = os.path.join(out_dir, "merge_%s.ld" % p)
    open(script, "w").write("SECTIONS { zp_%s_data : { *(.data .data.*) } zp_%s_bss : { *(.bss .bss.* COMMON) } }\n" % (p, p))
    merged = os.path.join(out_dir, p + ".r.o")
    r = subprocess.run([LD, "-r", "-T", script, "-o", merged] + objl, capture_output=True, text=True)
    if r.returncode:
        print("%-18s ld: %s" % (p, r.stderr.strip().splitlines()[0][:150]))
        continue
    head = None
    hc = os.path.join(ROOT, "modules", p, "head.c")
    if os.path.exists(hc):
        m = re.search(r"static struct (\w+) (\w+) HEAD_SECTION", open(hc).read())
        if m:
            head = m.group(2)
    merged_of[p] = merged
    defined_of[p] = {l.split()[2] for l in nm(["--defined-only", "-g", merged]) if len(l.split()) == 3}
    undef_of[p] = {l.split()[1] for l in nm(["-u", merged]) if len(l.split()) == 2}
    info[p] = (file_name, head, len(objl), len(missing))

# a program's undefined name that the resident lacks and one other program defines: that program keeps the name global
# (the Chao areas call into CHAO's functions, which the Dreamcast placed at fixed addresses)
owners = collections.defaultdict(set)
for p, ds in defined_of.items():
    for n in ds:
        owners[n].add(p)
export = collections.defaultdict(set)
for p, us in undef_of.items():
    for n in us - resident:
        if len(owners.get(n, ())) == 1:
            export[next(iter(owners[n]))].add(n)
        elif p.startswith("chaostg") and "chao" in owners.get(n, ()):
            export["chao"].add(n)   # a Chao area runs with CHAO.PRS loaded: its shared functions are CHAO's

def section_ends(p):
    """the end addresses of the sections splits.txt lists (B, BSG...): the names the programs end their bss at"""
    out = {}
    for line in open(os.path.join(ROOT, "config", p, "splits.txt")):
        w = line.split()
        if len(w) == 3 and w[1].startswith("0x") and w[2].startswith("0x") and w[0].isalpha() and w[0].isupper():
            out[w[0]] = int(w[2], 16)
    return out


def symbols_of(p):
    """config/<p>/symbols.txt: name -> address, for the names the game keeps at fixed addresses"""
    out = {}
    f = os.path.join(ROOT, "config", p, "symbols.txt")
    if os.path.exists(f):
        for line in open(f):
            w = line.split()
            if len(w) >= 2 and w[0].startswith("0x"):
                out.setdefault(w[1], int(w[0], 16))
    return out

defsyms = []
rows, report = [], {}
for p, merged in merged_of.items():
    file_name, head, nobj, nmiss = info[p]
    lst = os.path.join(out_dir, p + ".localize")
    open(lst, "w").write("\n".join(sorted(defined_of[p] - export[p])) + "\n")
    cmd = [OC, "--localize-symbols=" + lst]
    if head:
        cmd += ["--redefine-sym", "%s=zprog_%s_head" % (head, p), "--globalize-symbol=zprog_%s_head" % p]
    # a name left undefined that symbols.txt places at a RAM address: the file image the game loads there holds it. Each program
    # gets its own copy of the name (zp_<program>_<name>): the same name sits at other addresses in other programs
    syms = symbols_of(p)
    ends = section_ends(p)
    for n in undef_of[p]:
        # NAME_sg_bss_end is section BSG's end, NAME_bss_end section B's
        if n.endswith("_sg_bss_end") and "BSG" in ends:
            syms[n] = ends["BSG"]
        elif n.endswith("_bss_end") and "B" in ends:
            syms[n] = ends["B"]
    fixed = sorted(n for n in undef_of[p] - resident if not n.startswith("__aeabi") and not owners.get(n)
                   and n in syms and (syms[n] >> 24) in (0x0c, 0x8c) and (syms[n] & 0xFFFFFF) >= RAM_AREAS)
    for n in fixed:
        cmd += ["--redefine-sym", "%s=zp_%s_%s" % (n, p, n)]
        defsyms.append("zp_%s_%s = zeebo_ram + 0x%X;" % (p, n, syms[n] & 0xFFFFFF))
    out = os.path.join(out_dir, p + ".o")
    subprocess.run(cmd + [merged, out], check=True)
    und = sorted(n for n in undef_of[p] - resident if not n.startswith("__aeabi") and not owners.get(n) and n not in fixed
                 and n != "end")
    report[p] = "%d objs, %d missing, exports %d, at fixed addresses %d, undefined beyond: %d %s" % (
        nobj, nmiss, len(export[p]), len(fixed), len(und), und[:5])
    rows.append((p, file_name, head))

for p, r in report.items():
    if "undefined beyond: 0" not in r or " 0 missing" not in r:
        print("%-18s %s" % (p, r))
open(os.path.join(out_dir, "defsyms.ld"), "w").write("/* GENERATED by link_programs.py: the names the programs keep at fixed RAM addresses */\n" + "\n".join(defsyms) + "\n")
print("%d names at fixed addresses -> defsyms.ld" % len(defsyms))
# what the resident must keep for the programs (--gc-sections would drop a function only a program calls), and the room the
# two regions need: the programs' text, rodata, data and bss (the .o sizes) of the largest, and the largest Chao area
need = set()
size_of = {}
for p, merged in merged_of.items():
    need |= (undef_of[p] & resident)
    tot = 0
    for l in subprocess.run(["arm-none-eabi-size", "-A", merged], capture_output=True, text=True).stdout.splitlines():
        w = l.split()
        if len(w) == 3 and w[0] not in ("section",) and not w[0].startswith((".comment", ".ARM.attributes", ".debug")):
            tot += (int(w[1]) + 31) & ~31
    size_of[p] = tot
open(os.path.join(out_dir, "needed_symbols.txt"), "w").write("\n".join(sorted(need)) + "\n")
area = max((v for k, v in size_of.items() if k.startswith("chaostg")), default=0)
prog = max((v for k, v in size_of.items() if not k.startswith("chaostg")), default=0)
open(os.path.join(out_dir, "regions.txt"), "w").write("zovl_prog_size=%d\nzovl_area_size=%d\n" % ((prog + 0xFFFF) & ~0xFFFF, (area + 0xFFFF) & ~0xFFFF))
print("keep %d resident names; regions: programs %d KB (%s), areas %d KB" % (
    len(need), prog >> 10, max(size_of, key=lambda k: size_of[k] if not k.startswith("chaostg") else 0), area >> 10))
lines = ["/* GENERATED by tools/zeebo/link_programs.py: the programs, by the disc file the loader asks for (their images: build/zeebo/ovl/<name>.ovl,",
         " * made by tools/zeebo/gen_ovl.py) */", "#include <stddef.h>", "#include \"programs_zeebo.h\"", "",
         "const struct zeebo_program zeebo_programs[] = {"]
for p, f, h in rows:
    if h:
        lines.append('    {"%s", "%s", %d},' % (f, p, 1 if p.startswith("chaostg") else 0))
lines += ["    {NULL, NULL, 0},", "};", ""]
open(reg, "w").write("\n".join(lines))
open(os.path.join(out_dir, "heads.txt"), "w").write("\n".join("%s zprog_%s_head" % (p, p) for p, f, h in rows if h) + "\n")
