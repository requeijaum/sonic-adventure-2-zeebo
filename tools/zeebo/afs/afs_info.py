#!/usr/bin/env python3
"""afs_info.py - parse AFS (plain, 'AFS\\0'), inspect ADX clips.
usage: afs_info.py FILE.AFS [--table] [--json out.json]
"""
import struct, sys, json, os
def parse_afs(f):
    f.seek(0); h=f.read(8)
    if h[:4]!=b'AFS\0': raise ValueError('not AFS')
    n=struct.unpack('<I',h[4:])[0]
    t=struct.unpack('<%dI'%(2*n),f.read(8*n))
    ents=list(zip(t[0::2],t[1::2]))
    # name-table pointer: right after TOC (or at first_off-8) ; plain AFS: 0/0
    f.seek(8+8*n); np_,ns=struct.unpack('<II',f.read(8))
    names=None
    if np_ and ns:
        f.seek(np_); b=f.read(ns); names=[b[i*48:i*48+32].split(b'\0')[0].decode('latin1') for i in range(n)]
    return ents,names
def adx_hdr(b):
    if len(b)<0x14 or b[0]!=0x80 or b[1]!=0: return None
    co=struct.unpack('>H',b[2:4])[0]
    enc,bs,bd,ch=b[4],b[5],b[6],b[7]
    rate,total=struct.unpack('>II',b[8:16])
    hp=struct.unpack('>H',b[16:18])[0]
    ver=b[18]
    d=dict(enc=enc,bs=bs,bd=bd,ch=ch,rate=rate,total=total,cutoff=hp,ver=ver,copy=co+4,loop=0,ls=0,le=0)
    if ver in (3,4) and len(b)>=0x30:
        if ver==3:
            if struct.unpack('>I',b[0x14+4:0x14+8])[0]==0 and False: pass
            lf=struct.unpack('>I',b[0x18:0x1c])[0]   # loop enabled? (v3: at 0x18 flag, 0x1C..)
            if lf==1 :
                d['loop']=1; d['ls']=struct.unpack('>I',b[0x1c:0x20])[0]; d['le']=struct.unpack('>I',b[0x24:0x28])[0]
    return d
def main():
    p=sys.argv[1]; f=open(p,'rb'); ents,names=parse_afs(f)
    rows=[]
    for i,(o,s) in enumerate(ents):
        f.seek(o); b=f.read(0x40); h=adx_hdr(b)
        r=dict(i=i,off=o,size=s,adx=h is not None)
        if h: r.update(h); r['dur']=h['total']/h['rate'] if h['rate'] else 0
        if names: r['name']=names[i]
        rows.append(r)
    ok=[r for r in rows if r['adx']]
    print(p,'entries',len(rows),'adx',len(ok),'name table',bool(names))
    end=max(o+s for o,s in ents); print('payload end',end,'file',os.path.getsize(p))
    from collections import Counter
    print('rate/ch/enc/bs/bd/cutoff/ver:',Counter((r['rate'],r['ch'],r['enc'],r['bs'],r['bd'],r['cutoff'],r['ver']) for r in ok))
    print('loop flags:',sum(r['loop'] for r in ok),' non-ADX:',[ (r['i'],r['size']) for r in rows if not r['adx']][:20])
    tot=sum(r['dur'] for r in ok); print('total duration %.1fs = %.1f min; payload %.2f MB; sum sizes %d'%(tot,tot/60,sum(r['size'] for r in ok)/1e6,sum(r['size'] for r in rows)))
    ds=sorted(r['dur'] for r in ok if r['dur']>0)
    if ds: print('dur min %.2f med %.2f p90 %.2f max %.2f; empty/0-len: %d'%(ds[0],ds[len(ds)//2],ds[int(len(ds)*.9)],ds[-1],len(ok)-len(ds)))
    if '--table' in sys.argv:
        for r in rows: print(r['i'],hex(r['off']),r['size'],*( [r['rate'],r['ch'],'%.2f'%r['dur'],r['loop']] if r['adx'] else ['-']))
    if '--json' in sys.argv: json.dump(rows,open(sys.argv[sys.argv.index('--json')+1],'w'))
if __name__=='__main__': main()
