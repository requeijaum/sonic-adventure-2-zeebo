#!/usr/bin/env python3
"""The overlay programs as images the resident loads: one file per program (build/zeebo/ovl/<name>.ovl).

    python3 tools/zeebo/gen_ovl.py RESIDENT.elf PROGS_DIR OVL_DIR

Each program (PROGS_DIR/<name>.o, from link_programs.py) is linked at the address of its region in the resident (zovl_prog, or
zovl_area for a Chao area), with the resident's own symbols (--just-symbols), so that its calls and data references reach the
resident at the addresses the resident has. A Chao area also takes CHAO's (it runs beside it). The module that holds the
resident is relocated by the loader at start-up; the image is not, so its absolute words (R_ARM_ABS32) get the same shift when
it is loaded: .ovl lists them. Relative branches stay right: the region lies in the module, which moves as a whole.

.ovl (u32 little-endian): 'OVL2', link address of the region, address of the region symbol in the resident (the shift is the
region's address now minus it), image bytes, bss bytes, offset of the head in the image, count of relocations, then the
relocation words (the offset into the image, the class in the top two bits: see the comments in the code), then the image.
OVL3's last header word is the resident's gdFsOpen address (the shift of the code side is gdFsOpen's address now minus it).
"""
import os, re, struct, subprocess, sys

resident, progs_dir, ovl_dir = sys.argv[1:4]
os.makedirs(ovl_dir, exist_ok=True)
NM, LD, OC, RE = "arm-none-eabi-nm", "arm-none-eabi-ld", "arm-none-eabi-objcopy", "arm-none-eabi-readelf"


def symbols(elf):
    out = {}
    for l in subprocess.run([NM, elf], capture_output=True, text=True).stdout.splitlines():
        w = l.split()
        if len(w) == 3:
            out[w[2]] = int(w[0], 16)
    return out


res = symbols(resident)
# where the resident's read-write segment starts: the module loads its two segments apart, so an address into the first (code,
# rodata) moves by another amount than one into the second (data, bss, the regions, the RAM block)
rw_start = None
for l in subprocess.run([RE, "-SW", resident], capture_output=True, text=True).stdout.splitlines():
    m = re.match(r"\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+([0-9a-f]+)\s+[0-9a-f]+\s+([0-9a-f]+)\s+\d+\s+(\S*)\s", l)
    if m and "W" in m.group(4) and "A" in m.group(4) and int(m.group(2), 16):
        a = int(m.group(2), 16)
        rw_start = a if rw_start is None else min(rw_start, a)
ro_ref = res["gdFsOpen"]
libgcc = subprocess.run(["arm-none-eabi-gcc", "-mcpu=arm1136j-s", "-mfloat-abi=soft", "-print-libgcc-file-name"],
                        capture_output=True, text=True).stdout.strip()
heads = dict(l.split() for l in open(os.path.join(progs_dir, "heads.txt")) if l.strip())
order = sorted(heads, key=lambda p: (p.startswith("chaostg"), p))   # CHAO before the areas that call it
types = {}
total = 0
for p in order:
    area = p.startswith("chaostg")
    region = "zovl_area" if area else "zovl_prog"
    base = res[region]
    script = os.path.join(ovl_dir, p + ".ld")
    open(script, "w").write(
        "SECTIONS {\n . = 0x%X;\n .zimg : { *(.head) *(.text .text.*) *(.rodata .rodata.*) . = ALIGN(4); *(zp_%s_data) *(.data .data.*) "
        ". = ALIGN(4); }\n .zbss (NOLOAD) : { *(zp_%s_bss) *(.bss .bss.* COMMON) . = ALIGN(4); }\n"
        " end = .;   /* where the program ends: its own, not the resident's */\n /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.ARM.attributes) *(.ARM.exidx) }\n}\n" % (base, p, p))
    elf = os.path.join(ovl_dir, p + ".elf")
    cmd = [LD, "-o", elf, "--emit-relocs", "-T", script, "--just-symbols=" + resident]
    if area:
        cmd.append("--just-symbols=" + os.path.join(ovl_dir, "chao.elf"))
    cmd += [os.path.join(progs_dir, p + ".o")]
    dsy = os.path.join(progs_dir, "defsyms.ld")
    if os.path.exists(dsy):
        cmd.append(dsy)
    cmd += [libgcc]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        print("%-16s LD FAILED: %s" % (p, "; ".join(sorted(set(re.findall(r"undefined reference to `([^']+)'", r.stderr)))[:6]) or r.stderr[:200]))
        continue
    img = os.path.join(ovl_dir, p + ".bin")
    subprocess.run([OC, "-O", "binary", "--only-section=.zimg", elf, img], check=True)
    image = open(img, "rb").read()
    secs = subprocess.run([RE, "-SW", elf], capture_output=True, text=True).stdout
    m = re.search(r"\.zbss\s+\S+\s+\S+\s+\S+\s+([0-9a-f]+)", secs)
    bss = int(m.group(1), 16) if m else 0
    # each relocation by class: 0 absolute word into the read-write side (the regions, data, bss: moves as the data does),
    # 1 absolute word into the resident's code or rodata, 2 a call or jump to it (the offset changes by the two segments'
    # difference). What stays inside the image or is a call within it needs nothing
    rels = []
    end = base + len(image) + bss
    for l in subprocess.run([RE, "-rW", elf], capture_output=True, text=True).stdout.splitlines():
        w = l.split()
        if len(w) >= 3 and re.fullmatch(r"[0-9a-f]{8}", w[0]) and w[2].startswith("R_ARM"):
            types[w[2]] = types.get(w[2], 0) + 1
            off = int(w[0], 16) - base
            if not 0 <= off < len(image) - 3:
                continue
            word = struct.unpack_from("<I", image, off)[0]
            if w[2] == "R_ARM_ABS32":
                rels.append(off | ((1 if word < rw_start else 0) << 30))
            elif w[2] in ("R_ARM_CALL", "R_ARM_JUMP24"):
                disp = word & 0xFFFFFF
                if disp & 0x800000:
                    disp -= 0x1000000
                target = base + off + 8 + disp * 4
                if target < rw_start:
                    rels.append(off | (2 << 30))
    syms = symbols(elf)
    head = syms.get("zprog_%s_head" % p)
    if head is None:
        print("%-16s no head symbol" % p)
        continue
    rels = sorted(set(rels))
    with open(os.path.join(ovl_dir, p + ".ovl"), "wb") as f:
        f.write(b"OVL3" + struct.pack("<IIIIIII", base, base, len(image), bss, head - base, len(rels), ro_ref))
        f.write(struct.pack("<%dI" % len(rels), *rels))
        f.write(image)
    total += len(image) + len(rels) * 4
    print("%-16s image %8d  bss %7d  relocs %6d" % (p, len(image), bss, len(rels)))
print("relocation types seen:", types)
print("%d bytes in .ovl files" % total)
