#!/usr/bin/env python3
"""Sonic Adventure 2 (Dreamcast) main-file codec and reader.

    python3 tools/zeebo/sa2save.py FILE.VMS|VMU.bin [...]   # print a summary
    python3 tools/zeebo/sa2save.py --json OUT FILE...       # and write rows

Layout comes from src/save/save.h and src/save/save.c: a 640-byte VMS header (128 + a 512-byte
icon), then struct save_data (0x1f4c + 0x200 = 8460 bytes) encrypted word by word
(w += STEP, then w ^= key, with key += STEP per word), with the 18-block file padded to 9216.
checksum = u32 sum of the decrypted bytes after the first 4. A VMU image (131072 bytes) is
read through tools' VMU parser if ~/projects/dreamcast-vmu-sync/src/vmu_parse.py exists.
Offsets (verified against 65 saves that all pass the checksum) follow from the struct with the
SH-4 alignment the decomp builds with: stages 108, cart 6364, kart 6636, boss totals 6676,
chao emblems 7084, played 7094, flags 7102, bits 7614, awards 7700, download times 7712.
"""
import json
import os
import struct
import sys

KEY, STEP, M = 0x5A455441, 0x4E414E41, 0xFFFFFFFF
HDR, DATA = 640, 0x1F4C + 0x200
OFF = dict(stages=108, cart=6364, kart=6636, boss=6676, chao=7084, played=7094,
           flags=7102, bits=7614, awards=7700, dl=7712)
STAGE_SIZE = 136
FLAGS, BITS, BIT_BYTES = 512, 610, 86
STAGES = {3: "Green Forest", 4: "White Jungle", 5: "Pumpkin Hill", 6: "Sky Rail", 7: "Aquatic Mine",
          8: "Security Hall", 9: "Prison Lane", 10: "Metal Harbor", 11: "Iron Gate", 12: "Weapons Bed",
          13: "City Escape", 14: "Radical Highway", 16: "Wild Canyon", 17: "Mission Street",
          18: "Dry Lagoon", 21: "Sand Ocean", 22: "Crazy Gadget", 23: "Hidden Base",
          24: "Eternal Engine", 25: "Death Chamber", 26: "Egg Quarters", 27: "Lost Colony",
          28: "Pyramid Cave", 30: "Final Rush", 31: "Green Hill", 32: "Meteor Herd", 40: "Final Chase",
          43: "Cosmic Wall", 44: "Mad Space", 19: "Versus Sonic 1", 20: "Versus Mech 1",
          29: "Versus Mech 2", 33: "Versus Knuckles", 42: "Versus Sonic 2", 34: "Relay Sonic",
          35: "Relay Eggman", 36: "Relay Tails", 37: "Relay Rouge", 38: "Relay Knuckles"}
RANK = {0: "-", 1: "E", 2: "D", 3: "C", 4: "B", 5: "A"}


def decrypt(b):
    out, key = bytearray(), KEY
    for i in range(len(b) // 4):
        w = struct.unpack_from("<I", b, i * 4)[0]
        out += struct.pack("<I", (((w ^ key) & M) - STEP) & M)
        key = (key + STEP) & M
    return bytes(out) + b[len(b) // 4 * 4:]


def encrypt(b):
    out, key = bytearray(), KEY
    for i in range(len(b) // 4):
        w = struct.unpack_from("<I", b, i * 4)[0]
        out += struct.pack("<I", ((w + STEP) & M) ^ key)
        key = (key + STEP) & M
    return bytes(out) + b[len(b) // 4 * 4:]


def checksum(d):
    return sum(d[4:DATA]) & M


def fix_checksum(d):
    d = bytearray(d)
    struct.pack_into("<I", d, 0, checksum(d))
    return bytes(d)


def load(raw):
    """raw: a main file's bytes (VMS). Returns (save_data bytes, checksum ok)."""
    d = decrypt(raw[HDR:HDR + DATA])
    return d, struct.unpack_from("<I", d)[0] == checksum(d)


def stage_ranks(d):
    return [list(struct.unpack_from("5b", d, OFF["stages"] + i * STAGE_SIZE)) for i in range(46)]


def summary(d):
    ranks = stage_ranks(d)
    plays = [list(struct.unpack_from("<5H", d, OFF["stages"] + i * STAGE_SIZE + 6)) for i in range(46)]
    flags = [i for i in range(FLAGS) if d[OFF["flags"] + i]]
    bits = [i for i in range(BITS) if i // 8 < BIT_BYTES and d[OFF["bits"] + i // 8] >> (i % 8) & 1]
    return dict(
        progress=list(d[10:13]), emblems=d[13], text_language=d[8], voice_language=d[9],
        character=d[15], last_stage=d[16], lives=list(struct.unpack_from("<2h", d, 28)),
        play_steps=struct.unpack_from("<i", d, 40)[0],
        ranked=sum(1 for r in ranks for x in r if x > 0), a_ranks=sum(1 for r in ranks for x in r if x == 5),
        stages={i: dict(ranks=ranks[i], plays=plays[i]) for i in range(46) if any(ranks[i]) or any(plays[i])},
        kart_emblems=sum(1 for i in range(3) if d[OFF["kart"] + i * 13 + 12]),
        chao_emblems=sum(1 for x in d[OFF["chao"]:OFF["chao"] + 10] if x),
        played=list(d[OFF["played"]:OFF["played"] + 8]),
        awards=sum(1 for x in d[OFF["awards"]:OFF["awards"] + 12] if x),
        flags=flags, bits=bits)


def files_of(path):
    """Yield (name, bytes) for a .VMS file or each file of a 128 KiB VMU image."""
    raw = open(path, "rb").read()
    if len(raw) == 131072:
        sys.path.insert(0, os.path.expanduser("~/projects/dreamcast-vmu-sync/src"))
        from vmu_parse import VMUImage  # type: ignore
        for f in VMUImage(raw).files:
            yield f.filename.strip(), f.data
    else:
        yield os.path.basename(path), raw


def main(argv):
    out = None
    if argv[:1] == ["--json"]:
        out, argv = argv[1], argv[2:]
    rows = []
    for path in argv:
        for name, raw in files_of(path):
            if not name.startswith("SONIC2___S") and not path.upper().endswith(".VMS"):
                continue
            if len(raw) < HDR + DATA:
                continue
            d, ok = load(raw)
            s = summary(d) if ok else {}
            rows.append(dict(path=path, name=name, crc=ok, **s))
            print("%s [%s] crc=%s progress=%s emblems=%s ranked=%s A=%s awards=%s" % (
                os.path.basename(path), name, ok, s.get("progress"), s.get("emblems"),
                s.get("ranked"), s.get("a_ranks"), s.get("awards")))
    if out:
        json.dump(rows, open(out, "w"), indent=1)


if __name__ == "__main__":
    main(sys.argv[1:])
