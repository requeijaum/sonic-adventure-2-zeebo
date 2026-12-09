#!/usr/bin/env python3
"""ahx_check.py AFS [first last]: decode every clip with player/ahx_test (integer C) and with ffmpeg (padded frames), report max/mean |diff|."""
import sys,os,subprocess,json,struct,numpy as np
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from ahx_frames import decode_ffmpeg
from afs_info import parse_afs,adx_hdr
afs=sys.argv[1]; here=os.path.dirname(os.path.abspath(__file__))
f=open(afs,'rb'); ents,_=parse_afs(f); n=len(ents)
a=int(sys.argv[2]) if len(sys.argv)>2 else 0; z=int(sys.argv[3]) if len(sys.argv)>3 else n-1
raw='/tmp/ahx_chk_%d.raw'%os.getpid()
out=subprocess.run([here+'/../player/ahx_test',afs,str(a),str(z),raw],capture_output=True,text=True).stdout.split('\n')
mine=np.frombuffer(open(raw,'rb').read(),'<i2'); os.remove(raw)
lens=[];errs=0
for l in out:
    if l.strip():
        i,t,e=map(int,l.split()); lens.append((i,t)); errs+=e
offs=np.cumsum([0]+[t for _,t in lens])
def chk(k):
    i,t=lens[k]; g=open(afs,'rb'); o,s=ents[i]; g.seek(o); b=g.read(s)
    h=adx_hdr(b); _,pcm,_e=decode_ffmpeg(b); ref=np.frombuffer(pcm,'<i2')[:h['total']].astype(int)
    m=mine[offs[k]:offs[k+1]].astype(int)
    if len(ref)!=len(m) or t!=h['total']: return (i,-1,0)
    d=np.abs(ref-m); return (i,int(d.max()) if len(d) else 0,float(d.mean()) if len(d) else 0)
with ThreadPoolExecutor(8) as ex: res=list(ex.map(chk,range(len(lens))))
bad=[r for r in res if r[1]<0]; mx=max(r[1] for r in res)
print(afs,'clips',len(res),'read errors',errs,'length mismatches',len(bad),bad[:5],'max |diff| LSB',mx,'worst clip',max(res,key=lambda r:r[1]),'mean of means %.3f'%np.mean([r[2] for r in res]),'samples',int(offs[-1]))
import collections;print('diff histogram max-per-clip:',sorted(collections.Counter(r[1] for r in res).items()))
