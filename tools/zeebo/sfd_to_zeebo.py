#!/usr/bin/env python3
"""sfd_to_zeebo.py IN.SFD OUTDIR  -> OUTDIR/eNNNN.m1v (320x240 MPEG-1 ES, 1000k, closed GOP 15, 2 B) +
eNNNN_j.mp3 (ADX audio ch 0 = Japanese) + eNNNN_e.mp3 (ADX ch 1 = English), MP3 96k stereo 44.1k.
Prints one JSON line of facts (PTS of first video/audio packets, durations, sizes, sha1)."""
import hashlib, json, os, subprocess, sys
src, out = sys.argv[1], sys.argv[2]
base = os.path.splitext(os.path.basename(src))[0].lower()
os.makedirs(out, exist_ok=True)
def run(a): subprocess.run(["ffmpeg","-hide_banner","-v","error","-y"]+a, check=True)
def probe(args):
    return subprocess.check_output(["ffprobe","-v","error"]+args, text=True).strip()
def first_pts(sel):
    o = probe(["-select_streams",sel,"-show_entries","packet=pts_time","-read_intervals","%+#3","-of","csv=p=0",src])
    return [float(x) for x in o.split() if x]
v = f"{out}/{base}.m1v"
run(["-i",src,"-map","0:v:0","-an","-vf","scale=320:240:flags=bicubic","-c:v","mpeg1video","-r","30000/1001",
     "-g","15","-bf","2","-flags","+cgop","-sc_threshold","1000000000","-b:v","1000k","-maxrate","1000k","-bufsize","300k","-f","mpeg1video",v])
mp = {}
for i,l in ((0,"j"),(1,"e")):
    p = f"{out}/{base}_{l}.mp3"
    run(["-i",src,"-map",f"0:a:{i}","-vn","-af","aresample=44100","-ar","44100","-ac","2","-c:a","libmp3lame","-b:a","96k","-f","mp3",p])
    mp[l] = p
info = dict(name=base, src_bytes=os.path.getsize(src),
    src_video_dur=float(probe(["-select_streams","v:0","-show_entries","stream=duration","-of","csv=p=0",src]).strip(",")),
    src_audio_dur=[float(probe(["-select_streams",f"a:{i}","-show_entries","stream=duration","-of","csv=p=0",src])) for i in (0,1)],
    first_video_pts=first_pts("v:0")[:1], first_audio_pts=[first_pts(f"a:{i}")[:1] for i in (0,1)])
files = {"m1v": v, "j": mp["j"], "e": mp["e"]}
info["files"] = {k: dict(file=os.path.basename(p), bytes=os.path.getsize(p), sha1=hashlib.sha1(open(p,"rb").read()).hexdigest()) for k,p in files.items()}
print(json.dumps(info))
