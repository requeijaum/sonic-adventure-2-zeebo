#!/usr/bin/env python3
"""encgrid.py FILE.SFD OUT.json : size grid for one SFD (run on the ryzen). Deletes its temporaries."""
import json, os, subprocess, sys, tempfile
src, out = sys.argv[1], sys.argv[2]
tmp = tempfile.mkdtemp(dir=os.path.expanduser("~/ssd200-offload/fmv"))
def ff(args, o):
    p = os.path.join(tmp, o)
    subprocess.run(["ffmpeg", "-hide_banner", "-v", "error", "-y", "-i", src] + args + [p], check=True)
    s = os.path.getsize(p); os.remove(p); return s
dur = float(subprocess.check_output(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=duration", "-of", "csv=p=0", src]).split()[0].strip(b","))
r = {"file": os.path.basename(src), "sfd_bytes": os.path.getsize(src), "dur": dur}
V = ["-map", "0:v", "-an"]
def m1(w, h, kb, fps=None):
    a = V + ["-vf", f"scale={w}:{h}:flags=bicubic"] + (["-r", fps] if fps else []) + ["-c:v", "mpeg1video", "-g", "15", "-bf", "2", "-b:v", f"{kb}k", "-maxrate", f"{kb}k", "-bufsize", "300k", "-f", "mpeg1video"]
    return ff(a, "x.m1v")
def h264(w, h, kb, fps):
    a = V + ["-vf", f"scale={w}:{h}:flags=bicubic"] + ["-r", fps, "-c:v", "libx264", "-profile:v", "baseline", "-level", "3.0", "-preset", "slow", "-b:v", f"{kb}k", "-maxrate", f"{int(kb*1.5)}k", "-bufsize", f"{kb*2}k", "-g", "60", "-f", "mp4"]
    return ff(a, "x.mp4")
for kb in (600, 1000, 1500): r[f"m1_320x240_30_{kb}k"] = m1(320, 240, kb)
r["m1_320x240_24_800k"] = m1(320, 240, 800, "24000/1001")
r["m1_256x192_30_600k"] = m1(256, 192, 600)
for kb in (250, 400, 600): r[f"h264_320x240_15_{kb}k"] = h264(320, 240, kb, "15")
for kb in (400, 700): r[f"h264_320x240_24_{kb}k"] = h264(320, 240, kb, "24000/1001")
r["h264_480x336_24_900k"] = h264(480, 336, 900, "24000/1001")
# audio: ADX stream 0 as stored (36 KB/s) vs MP3 re-encode of stream 0
A = ["-map", "0:a:0", "-vn"]
r["audio_adx_one_ch_bytes"] = int(dur * 0)  # filled below from packet sizes
pk = subprocess.check_output(["ffprobe", "-v", "error", "-select_streams", "a:0", "-show_entries", "packet=size", "-of", "csv=p=0", src]).split()
r["audio_adx_one_ch_bytes"] = sum(int(x) for x in pk)
for kb in (64, 96, 128): r[f"mp3_32k_st_{kb}k"] = ff(A + ["-c:a", "libmp3lame", "-b:a", f"{kb}k", "-f", "mp3"], "x.mp3")
r["mp3_22k_st_64k"] = ff(A + ["-ar", "22050", "-c:a", "libmp3lame", "-b:a", "64k", "-f", "mp3"], "y.mp3")
os.rmdir(tmp)
json.dump(r, open(out, "w"))
print(r["file"], "done")
