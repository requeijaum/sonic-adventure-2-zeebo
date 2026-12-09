#!/usr/bin/env python3
"""Float reference MPEG-2 LSF layer II (AHX) decoder (numpy), used to validate tables and then the integer C decoder."""
import re,sys,json,numpy as np
sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from ahx_frames import split_frames
PLM='/home/rafaelfrequiao/projects/sonic-adventure-zeebo/build/zeebo/game/gen/pl_mpeg.orig.h'
def load_window():
    t=open(PLM).read(); i=t.index('PLM_AUDIO_SYNTHESIS_WINDOW[] = {'); j=t.index('};',i)
    return np.array([float(x) for x in re.findall(r'-?\d+\.\d+',t[i:j])])
NBAL=[4]*4+[3]*7+[2]*19
# quantizer classes by alloc index per nbal
CL4=[0,3,5,7,9]+[(1<<b)-1 for b in range(4,15)]
CL3=[0,3,5,9]+[(1<<b)-1 for b in range(4,8)]
CL2=[0,3,5,9]
def qclass(sb,a):
    L={4:CL4,3:CL3,2:CL2}[NBAL[sb]][a]
    grouped = L in (3,5,9) and not (NBAL[sb]==4 and a==3)
    # (4-bit table idx3 = 7 levels, 3 bits direct)
    bits={3:5,5:7,9:10}[L] if grouped else (L+1-1).bit_length()
    return L,grouped,bits
SF=[2.0*2**(-i/3.0) for i in range(63)]
class Bits:
    def __init__(s,b): s.b=b;s.p=0
    def get(s,n):
        v=0
        for _ in range(n):
            v=(v<<1)|((s.b[s.p>>3]>>(7-(s.p&7)))&1); s.p+=1
        return v
def parse_frame(fr):
    br=Bits(fr[4:]); a=[br.get(NBAL[sb]) for sb in range(30)]
    si=[br.get(2) if a[sb] else 0 for sb in range(30)]
    sf=[[0,0,0] for _ in range(30)]
    for sb in range(30):
        if not a[sb]: continue
        m=si[sb]
        if m==0: sf[sb]=[br.get(6) for _ in range(3)]
        elif m==1: x=br.get(6); y=br.get(6); sf[sb]=[x,x,y]
        elif m==2: x=br.get(6); sf[sb]=[x,x,x]
        else: x=br.get(6); y=br.get(6); sf[sb]=[x,y,y]
    S=np.zeros((12,3,32))   # [group][sample][sb]
    for g in range(12):
        for sb in range(30):
            if not a[sb]: continue
            L,grp,bits=qclass(sb,a[sb]); part=g//4
            code=br.get(bits)
            if grp: cs=[code%L,(code//L)%L,code//(L*L)]
            else: cs=[code]*0+[br.get(bits) if i else code for i in range(3)]
            for k,c in enumerate(cs):
                S[g,k,sb]=(2*c+1-L)/L*SF[sf[sb][part]] if sf[sb][part]<63 else 0
    return S,br.p
def synth(S,D,state):
    N=np.array([[np.cos((16+i)*(2*k+1)*np.pi/64) for k in range(32)] for i in range(64)])
    out=[]
    V=state
    for g in range(12):
        for k in range(3):
            V=np.roll(V,64); V[:64]=N@S[g,k]
            U=np.zeros(512)
            for i in range(8):
                U[i*64:i*64+32]=V[i*128:i*128+32]; U[i*64+32:i*64+64]=V[i*128+96:i*128+128]
            W=U*D
            out.append(W.reshape(16,32).sum(0))
    return np.concatenate(out),V
if __name__=='__main__':
    import itertools,subprocess
    sys.path.insert(0,'.')
    from ahx_frames import decode_ffmpeg
    rows=json.load(open('EVENT_ADX_E.AFS.json'));f=open('/home/rafaelfrequiao/projects/sa2-zeebo-stuff/disc/files/SONIC2/EVENT_ADX_E.AFS','rb')
    r=rows[5];f.seek(r['off']);b=f.read(r['size']);fr,pcm,_=decode_ffmpeg(b)
    ref=np.frombuffer(pcm,'<i2').astype(float)
    Dp=load_window()/32768
    nfr=6
    Ss=[parse_frame(x)[0] for x in fr[:nfr]]
    best=None
    for signs in itertools.product([1,-1],repeat=8):
        D=Dp*np.repeat(signs,64)
        V=np.zeros(1024);o=[]
        for S in Ss:
            y,V=synth(S,D,V);o.append(y)
        y=np.concatenate(o)*32768/ 1  # scale test
        e=np.abs(y-ref[:len(y)]).max() if True else 0
        if best is None or e<best[0]: best=(e,signs,y)
    print('best err',best[0],best[1],'ref rms',np.sqrt((ref[:nfr*1152]**2).mean()))
