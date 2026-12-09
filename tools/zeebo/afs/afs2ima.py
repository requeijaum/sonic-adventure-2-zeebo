#!/usr/bin/env python3
"""afs2ima.py AFS out.zva [--ids a:b[:step]] [--mp3 KBPS]   (FALLBACK path, not the recommendation)
Decodes the AHX clips with the integer decoder (player/ahx_test), encodes each to a 22.05 kHz mono IMA-ADPCM WAV (block 512 B)
(or MP3 with --mp3) and writes one pack + index:
  'ZVA1' u32 count | count x {u32 off, u32 size, u32 frames} (little endian, off from file start) | clip files.
Clip i of the pack = AFS entry i (entries not converted have size 0). Intermediates live in memory only."""
import sys,os,subprocess,struct,numpy as np
here=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,here)
from afs_info import parse_afs
afs,out=sys.argv[1],sys.argv[2]
ents,_=parse_afs(open(afs,'rb')); n=len(ents)
a,z,step=0,n-1,1
if '--ids' in sys.argv:
    p=[int(x) for x in sys.argv[sys.argv.index('--ids')+1].split(':')]; a,z=p[0],p[1]; step=p[2] if len(p)>2 else 1
mp3=int(sys.argv[sys.argv.index('--mp3')+1]) if '--mp3' in sys.argv else 0
dec=os.path.join(here,'..','player','ahx_test'); raw='/tmp/afs2ima_%d.raw'%os.getpid()
clips={}
for i in range(a,z+1,step):
    r=subprocess.run([dec,afs,str(i),str(i),raw],capture_output=True,text=True)
    pcm=open(raw,'rb').read()
    cmd=['ffmpeg','-v','error','-f','s16le','-ar','22050','-ac','1','-i','-']
    cmd+= ['-c:a','libmp3lame','-b:a','%dk'%mp3,'-write_xing','0','-id3v2_version','0','-f','mp3','-'] if mp3 else ['-c:a','adpcm_ima_wav','-block_size','512','-f','wav','-']
    clips[i]=(subprocess.run(cmd,input=pcm,capture_output=True).stdout,len(pcm)//2)
os.remove(raw)
hdr=8+12*n; off=hdr; idx=[]; body=b''
for i in range(n):
    if i in clips: d,fr=clips[i]; idx.append((off+len(body),len(d),fr)); body+=d
    else: idx.append((0,0,0))
with open(out,'wb') as f:
    f.write(b'ZVA1'+struct.pack('<I',n)+b''.join(struct.pack('<III',*t) for t in idx)+body)
print('clips',len(clips),'pack bytes',os.path.getsize(out),'frames',sum(v[1] for v in clips.values()))
