#!/usr/bin/env python3
"""make_dist.py - SA2 Zeebo distribution planner/packer (host side). DRY RUN BY DEFAULT.

  make_dist.py --disc ~/projects/sa2-zeebo-stuff/disc/files/SONIC2 \
               --build ~/projects/sonic-adventure-2-zeebo/build/zeebo \
               --scenario lite [--out DIR --execute] [--manifest m.json] [--budget-mib 1024]

Scenarios (override any with the flags): full = BGM 96k + movies + EN+JP voices; lite = BGM 64k, EN only, no movies;
minimal = BGM 48k, no voices, no movies. Reads only; never writes into --disc/--build.
Without --execute it writes just the manifest (--manifest) and prints the size report.
--execute writes the install tree under --out (copies/hardlinks, ZPAK v1 archives, ffmpeg re-encode when the BGM
bitrate/split differs from the build's 96k files); it refuses if the plan exceeds --max-write-mib (default 1100).

Runtime facts this encodes (see DIST-PLAN.md): the port opens, through zeebo_file_open (gdfs_zeebo.c, cwd "sonic2"):
programs as <name>.ovl at the applet root (the SH-4 <prog>.PRS are never read), data PRS/BIN/MLT/SCR/MPB/PVM/PVR/PVP/DRV,
event_adx[_e].afs (AHX voices, by game voice language), movie_zeebo/eNNNN.m1v. BGM and movie audio are played by
IMedia from a file NAME (loose files only): sonic2/<stem>.mp3 [+ <stem>_lp.mp3]. ADX and SFD are never read.
"""
import argparse, glob, hashlib, json, os, shutil, struct, subprocess, sys

MIB = 1 << 20
ZPAK_ALIGN = 2048
# measured on build/zeebo/ovl (67 files, zstd -19): 21,651,404 / 129,197,216
OVL_ZSTD_RATIO = 0.1676
# measured: zstd -19 of BIN+MLT+SCR+MPB (21.5 MB -> 6.59 MB)
SMALL_ZSTD_RATIO = 0.306

SCEN = {
    "full":    dict(bgm_kbps=96, bgm_split=True,  voices=["en", "jp"], movies=True,  movie_audio=["en", "jp"]),
    "lite":    dict(bgm_kbps=64, bgm_split=True,  voices=["en"],       movies=False, movie_audio=[]),
    "minimal": dict(bgm_kbps=48, bgm_split=True,  voices=[],           movies=False, movie_audio=[]),
}
DATA_EXT = {".prs", ".bin", ".mlt", ".scr", ".mpb", ".pvm", ".pvr", ".pvp", ".drv", ".gif", ".ini"}


def programs(build):
    """SH-4 program names the port replaces by .ovl (ports/zeebo/src/programs_zeebo.c)."""
    out = set()
    p = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(build))), "ports/zeebo/src/programs_zeebo.c")
    if not os.path.exists(p):
        p = os.path.expanduser("~/projects/sonic-adventure-2-zeebo/ports/zeebo/src/programs_zeebo.c")
    for l in open(p):
        if l.strip().startswith('{"'):
            out.add(l.split('"')[1].lower())
    return out


def adx_info(path):
    h = open(path, "rb").read(0x2c)
    rate, total = struct.unpack(">II", h[8:16])
    lf, ls, _, le, _ = struct.unpack(">IIIII", h[0x18:0x2c])
    loop = lf != 0 and le > ls
    return rate, total, (ls if loop else None), (le if loop else None)


def bgm_bytes(dur, kbps):
    return int(dur * kbps * 1000 / 8)


def plan(a):
    E = []  # entries
    def add(dst, src, size, cat, mode="loose", note=""):
        E.append(dict(dst=dst, src=src, size=size, cat=cat, mode=mode, note=note))
    prog = programs(a.build)
    # 1. code: .mod + .mif (BREW applet) ----------------------------------------------------------
    for f in ("sa2g.mod", "sa2g.mif"):
        p = os.path.join(a.build, f)
        add("mod/%s/%s" % (a.appid, f) if f.endswith(".mod") else "mif/%s.mif" % a.appid, p, os.path.getsize(p), "mod")
    # 2. overlays (replace the SH-4 program PRS) --------------------------------------------------
    for p in sorted(glob.glob(os.path.join(a.build, "ovl", "*.ovl"))):
        add(os.path.basename(p), p, os.path.getsize(p), "ovl", "pak:sa2_ovl.pak")
    # 3. disc data ----------------------------------------------------------------------------------
    for dp, _, fs in os.walk(a.disc):
        for f in sorted(fs):
            p = os.path.join(dp, f)
            rel = os.path.relpath(p, a.disc).replace(os.sep, "/").lower()
            ext = os.path.splitext(f)[1].lower()
            sz = os.path.getsize(p)
            if ext == ".prs" and f.lower() in prog:
                add("sonic2/" + rel, p, sz, "x_prog_prs", "skip", "SH-4 program; replaced by <name>.ovl")
            elif ext == ".adx":
                add("sonic2/" + rel, p, sz, "x_adx", "skip", "replaced by .mp3")
            elif ext == ".sfd":
                add("sonic2/" + rel, p, sz, "x_sfd", "skip", "replaced by movie_zeebo/*.m1v + mp3")
            elif ext == ".m1v":
                add("sonic2/" + rel, p, sz, "x_disc_m1v", "pak:sa2_video.pak" if a.disc_m1v else "skip",
                    "not opened by the port today (zmovie_zeebo looks only in movie_zeebo/); --disc-m1v to ship")
            elif ext == ".afs":
                lang = "en" if f.lower().endswith("_e.afs") else "jp"
                ok = lang in a.voices
                add("sonic2/" + rel, p, sz, "voice_" + lang, "loose" if ok else "skip",
                    "AHX voices, one single large file (stays loose: IFile seeks by offset)" if ok else "voice language not selected")
            elif ext in DATA_EXT:
                top = "event" if rel.startswith("event/") else "data"
                add("sonic2/" + rel, p, sz, "data_" + ("prs" if ext == ".prs" else "small"), "pak:sa2_%s.pak" % top)
            else:
                add("sonic2/" + rel, p, sz, "x_unknown", "skip", "unknown extension")
    # 4. BGM -----------------------------------------------------------------------------------------
    for p in sorted(glob.glob(os.path.join(a.disc, "*.ADX")) + glob.glob(os.path.join(a.disc, "*.adx"))):
        stem = os.path.splitext(os.path.basename(p))[0].lower()
        rate, total, ls, le = adx_info(p)
        dur = total / rate
        k = a.bgm_kbps
        if ls is None:
            add("sonic2/%s.mp3" % stem, p, bgm_bytes(dur, k), "bgm", "loose", "no loop")
        elif a.bgm_split:
            add("sonic2/%s.mp3" % stem, p, bgm_bytes(ls / rate, k), "bgm", "loose", "intro [0..loop_start]")
            add("sonic2/%s_lp.mp3" % stem, p, bgm_bytes((le - ls) / rate, k), "bgm", "loose", "loop body")
        else:
            add("sonic2/%s.mp3" % stem, p, bgm_bytes(dur, k), "bgm", "loose", "whole track (loop body duplicated in _lp)")
            add("sonic2/%s_lp.mp3" % stem, p, bgm_bytes((le - ls) / rate, k), "bgm", "loose", "loop body")
    # 5. movies (converted by tools/zeebo/sfd_to_zeebo.py, in build/sonic2/movie_zeebo) ---------------
    mdir = os.path.join(a.build, "sonic2", "movie_zeebo")
    seen = {}
    for p in sorted(glob.glob(os.path.join(mdir, "*"))):
        f = os.path.basename(p)
        if f.endswith(".json"):
            continue
        sz = os.path.getsize(p)
        if f.endswith(".m1v"):
            ok = a.movies
            add("sonic2/movie_zeebo/" + f, p, int(sz * a.m1v_kbps / 1000.0), "movie_video",
                "pak:sa2_video.pak" if ok else "skip", "" if ok else "movies off")
        elif f.endswith(".mp3"):
            lang = "en" if f.endswith("_e.mp3") else "jp"
            ok = a.movies and lang in a.movie_audio
            h = hashlib.sha1(open(p, "rb").read()).hexdigest()
            note = ""
            if ok and h in seen:       # identical J/E track: ship once (needs a name alias in zmovie_zeebo.c)
                note = "identical to %s (dedupe needs a code alias)" % seen[h]
            elif ok:
                seen[h] = f
            add("sonic2/movie_zeebo/" + f, p, sz, "movie_audio", "loose" if ok else "skip", note or ("" if ok else "off"))
    return E


def summarize(E, a):
    cat = {}
    for e in E:
        c = cat.setdefault(e["cat"], [0, 0])
        if e["mode"] != "skip":
            c[0] += 1; c[1] += e["size"]
        else:
            c.append(0)
    ship = [e for e in E if e["mode"] != "skip"]
    paks = {}
    for e in ship:
        if e["mode"].startswith("pak:"):
            n = e["mode"][4:]
            paks.setdefault(n, []).append(e)
    pak_bytes = {}
    for n, es in paks.items():
        off = ZPAK_ALIGN * ((8 + 40 * len(es) + ZPAK_ALIGN - 1) // ZPAK_ALIGN)
        for e in es:
            off += (e["size"] + ZPAK_ALIGN - 1) // ZPAK_ALIGN * ZPAK_ALIGN
        pak_bytes[n] = off
    loose_n = sum(1 for e in ship if e["mode"] == "loose") + sum(1 for e in ship if e["cat"] in ("mod",) and False)
    raw_total = sum(e["size"] for e in ship)
    packed_total = sum(e["size"] for e in ship if not e["mode"].startswith("pak:")) + sum(pak_bytes.values())
    ovl_raw = sum(e["size"] for e in ship if e["cat"] == "ovl")
    zstd_saving = ovl_raw * (1 - OVL_ZSTD_RATIO) + sum(e["size"] for e in ship if e["cat"] == "data_small") * (1 - SMALL_ZSTD_RATIO)
    return dict(cat=cat, ship_files=len(ship), raw_bytes=raw_total, packed_bytes=packed_total,
                files_loose_layout=len(ship), files_pack_layout=len(ship) - sum(len(v) for v in paks.values()) + len(paks),
                pak_bytes=pak_bytes, zstd_saving=zstd_saving)


def report(name, E, a):
    s = summarize(E, a)
    print("== scenario %s: bgm=%dk split=%s voices=%s movies=%s movie_audio=%s m1v_kbps=%d" % (
        name, a.bgm_kbps, a.bgm_split, ",".join(a.voices) or "-", a.movies, ",".join(a.movie_audio) or "-", a.m1v_kbps))
    print("  %-14s %6s %10s" % ("category", "files", "MiB"))
    for c, v in sorted(s["cat"].items(), key=lambda x: -x[1][1]):
        tag = "" if not c.startswith("x_") and v[1] else ""
        skipped = sum(e["size"] for e in E if e["cat"] == c and e["mode"] == "skip")
        nskipped = sum(1 for e in E if e["cat"] == c and e["mode"] == "skip")
        if v[0]:
            print("  %-14s %6d %10.1f" % (c, v[0], v[1] / MIB))
        elif nskipped:
            print("  %-14s %6s %10s   (skipped %d files, %.1f MiB)" % (c, "-", "-", nskipped, skipped / MIB))
    print("  SHIP loose-layout : %5d files %9.1f MiB" % (s["files_loose_layout"], s["raw_bytes"] / MIB))
    print("  SHIP pack-layout  : %5d files %9.1f MiB (2048-aligned ZPAK)" % (s["files_pack_layout"], s["packed_bytes"] / MIB))
    print("  with ovl+small data zstd (needs loader support): %9.1f MiB" % ((s["packed_bytes"] - s["zstd_saving"]) / MIB))
    for b in (a.budget_mib, 512):
        print("  vs %4d MiB budget: %s (%.1f%% used, %.1f MiB left)" % (b, "FITS" if s["packed_bytes"] / MIB <= b else "OVER",
              100.0 * s["packed_bytes"] / MIB / b, b - s["packed_bytes"] / MIB))
    return s


def write_zpak(path, es):
    es = sorted(es, key=lambda e: e["name"].encode())
    n = len(es)
    off = ZPAK_ALIGN * ((8 + 40 * n + ZPAK_ALIGN - 1) // ZPAK_ALIGN)
    hdr = b"ZPAK" + struct.pack("<I", n)
    offs = []
    for e in es:
        nm = e["name"].encode()
        assert len(nm) <= 31, "name too long for ZPAK name[32]: " + e["name"]
        hdr += nm.ljust(32, b"\0") + struct.pack("<II", off, e["size"])
        offs.append(off)
        off += (e["size"] + ZPAK_ALIGN - 1) // ZPAK_ALIGN * ZPAK_ALIGN
    with open(path, "wb") as f:
        f.write(hdr.ljust(offs[0] if offs else 0, b"\0"))
        for e, o in zip(es, offs):
            f.seek(o)
            f.write(open(e["real"], "rb").read())
        f.truncate(off)


def execute(E, a):
    ship = [e for e in E if e["mode"] != "skip"]
    est = summarize(E, a)["packed_bytes"] / MIB
    if est > a.max_write_mib:
        sys.exit("refusing to write %.0f MiB > --max-write-mib %d" % (est, a.max_write_mib))
    os.makedirs(a.out, exist_ok=True)
    paks = {}
    for e in ship:
        dst = os.path.join(a.out, e["dst"])
        if e["cat"] == "bgm":                      # re-encode from the ADX with ffmpeg (needs ffmpeg)
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            rate, total, ls, le = adx_info(e["src"])
            r = [] 
            if dst.endswith("_lp.mp3"):
                s44, e44 = round(ls * 44100 / rate), round(le * 44100 / rate)
                r = ["-af", "aresample=44100,atrim=start_sample=%d:end_sample=%d,asetpts=N/SR/TB" % (s44, e44)]
            elif ls is not None and a.bgm_split:
                r = ["-af", "aresample=44100,atrim=end_sample=%d,asetpts=N/SR/TB" % max(round(ls * 44100 / rate), 22050)]
            else:
                r = ["-af", "aresample=44100"]
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", e["src"]] + r + ["-c:a", "libmp3lame", "-b:a", "%dk" % a.bgm_kbps,
                           "-ac", "1" if a.mono else "2", "-ar", "44100", dst], check=True)
            continue
        if e["mode"].startswith("pak:"):
            paks.setdefault(e["mode"][4:], []).append(dict(name=e["dst"][7:] if e["dst"].startswith("sonic2/") else e["dst"], real=e["src"], size=os.path.getsize(e["src"])))
            continue
        os.makedirs(os.path.dirname(dst) or a.out, exist_ok=True)
        try:
            os.link(e["src"], dst)
        except OSError:
            shutil.copy2(e["src"], dst)
    for n, es in paks.items():
        write_zpak(os.path.join(a.out, n), es)
        print("wrote", n, len(es), "entries")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--disc", required=True)
    ap.add_argument("--build", required=True)
    ap.add_argument("--scenario", choices=list(SCEN) + ["all"], default="all")
    ap.add_argument("--appid", default="sa2g", help="BREW app id dir name (TODO: real id)")
    ap.add_argument("--bgm-kbps", type=int)
    ap.add_argument("--bgm-split", type=int, choices=(0, 1), help="1: intro-only name.mp3 + loop body (no duplicate loop)")
    ap.add_argument("--mono", action="store_true", help="mono BGM (execute only; size is bitrate-bound either way)")
    ap.add_argument("--voices", help="comma list of en,jp ('' none)")
    ap.add_argument("--movies", type=int, choices=(0, 1))
    ap.add_argument("--movie-audio", help="comma list en,jp")
    ap.add_argument("--m1v-kbps", type=int, default=1000, help="video bitrate of the staged .m1v is 1000; <1000 = estimate")
    ap.add_argument("--disc-m1v", action="store_true")
    ap.add_argument("--budget-mib", type=int, default=1024)
    ap.add_argument("--manifest")
    ap.add_argument("--out")
    ap.add_argument("--execute", action="store_true")
    ap.add_argument("--max-write-mib", type=int, default=1100)
    a = ap.parse_args()
    names = list(SCEN) if a.scenario == "all" else [a.scenario]
    base = vars(a).copy()
    results = {}
    for n in names:
        b = argparse.Namespace(**base)
        for k, v in SCEN[n].items():
            b.__dict__[k] = v
        for k in ("bgm_kbps", "bgm_split", "movies"):
            if base[k] is not None:
                b.__dict__[k] = bool(base[k]) if k != "bgm_kbps" else base[k]
        if base["voices"] is not None:
            b.voices = [x for x in base["voices"].split(",") if x]
        if base["movie_audio"] is not None:
            b.movie_audio = [x for x in base["movie_audio"].split(",") if x]
        E = plan(b)
        s = report(n, E, b)
        results[n] = dict(summary={k: v for k, v in s.items() if k != "cat"}, cat={k: v[:2] for k, v in s["cat"].items()},
                          entries=[{k: e[k] for k in ("dst", "size", "cat", "mode", "note")} for e in E if e["mode"] != "skip"])
        if a.execute:
            if len(names) != 1:
                sys.exit("--execute needs one --scenario")
            if not a.out:
                sys.exit("--execute needs --out")
            execute(E, b)
    if a.manifest:
        json.dump(results, open(a.manifest, "w"), indent=1)
        print("manifest:", a.manifest)


if __name__ == "__main__":
    main()
