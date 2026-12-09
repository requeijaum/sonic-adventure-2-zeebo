#!/usr/bin/env python3
"""voice_sizes.py: size per voice encoding option for each language (from the AFS json made by afs_info.py --json)."""
import json,math,sys
def clip_sizes(rows):
    T=[r['total'] for r in rows]
    d={}
    d['AHX as on disc (sum of clips)']=sum(r['size'] for r in rows)
    d['AHX packed w/o 36 B ADX headers']=sum(r['size']-36 for r in rows)
    d['IMA ADPCM 22.05k mono, WAV blocks of 512 B (+44 B hdr)']=sum(math.ceil(max(t-1,0)/1017)*512+44 for t in T)
    d['IMA ADPCM 16k mono (resampled), blocks 512 B']=sum(math.ceil(max(int(t*16000/22050)-1,0)/1017)*512+44 for t in T)
    for br in (32,48,64):
        d['MP3 mono 22.05k %d kbps CBR'%br]=sum(math.ceil((t+1105)/576)*int(72*br*1000/22050+0.0) + math.ceil((t+1105)/576)*0 for t in T)
    d['PCM16 22.05k mono']=sum(2*t+44 for t in T)
    d['ADX std 4-bit 22.05k mono (re-encode, 18 B/32 smp)']=sum(math.ceil(t/32)*18+0x24 for t in T)
    return d,sum(T)
for nm in sys.argv[1:]:
    rows=json.load(open(nm)); d,T=clip_sizes(rows)
    print('==',nm,len(rows),'clips, %.1f s = %.1f min'%(T/22050,T/22050/60))
    for k,v in d.items(): print('  %-58s %12d B  %7.2f MiB  %6.1f kbit/s avg'%(k,v,v/2**20,v*8/(T/22050)/1000))
