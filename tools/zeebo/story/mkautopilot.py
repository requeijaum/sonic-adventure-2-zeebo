#!/usr/bin/env python3
"""decode the City Escape attract demo's recorded pad (demo13.prs: 44-byte struct pad_demo_frame per game step, little endian)
to build/zeebo/autopilot13.bin: 24-byte records (u32 on, u32 press, s16 x1, s16 y1, s8 pushed +3 pad, s32 stick ang, f32 stroke bits) of player 0; frames after the last one with a button/stick are cut."""
import struct,sys
sys.path.insert(0,'.')
from prs import prs_decode
root='/home/rafaelfrequiao/projects/sonic-adventure-2-zeebo/build/zeebo/'
d=prs_decode(open(root+'sonic2/demo13.prs','rb').read())
n=len(d)//44; recs=[]; full=[]
for i in range(n):
    on0,on1,p0,p1,x0,x1_,y0,y1_,pu0,pu1=struct.unpack_from('<IIIIhhhhbb',d,i*44)
    ang0,str0=struct.unpack_from('<iI',d,i*44+28)
    recs.append((on0,x0,y0)); full.append(struct.pack('<IIhhb3xiI',on0,p0,x0,y0,pu0,ang0,str0))
last=max(i for i,r in enumerate(recs[:6000]) if r!=(0,0,0))
print('frames',last+1)
# the demo ends with Start (bit 3): cut at the first Start press so the tail is not played
for i,r in enumerate(recs[:last+1]):
    if r[0]&8: print('start at',i); last=i; break
open(root+'autopilot13.bin','wb').write(b''.join(full[:last+1]))
