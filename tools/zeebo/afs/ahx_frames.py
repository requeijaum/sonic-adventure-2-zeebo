#!/usr/bin/env python3
"""AHX (CRI MPEG-2 layer II, 22.05k mono) helpers.
Clip layout: ADX header (0x80 0x00, copyright offset, enc=0x10,...), data starts at copy+4,
frames: FF F5 E0 C0 + payload (header always the same, no CRC, bitrate idx 14 = 'frame is shorter than it says'),
trailer: 80 01 00 0C 'AHXE(c)CRI' end mark.  1152 samples per frame (mono, 22050 Hz).
split_frames(): sync-search split. pad_to_mp2(): pad each frame to 1044 B (160 kbps @22.05k) so ffmpeg/mpg123 can decode it."""
import struct,subprocess,sys
HDR=b'\xff\xf5\xe0\xc0'
def clip_info(b):
    cp=struct.unpack('>H',b[2:4])[0]+4
    return dict(data_off=cp,rate=struct.unpack('>I',b[8:12])[0],total=struct.unpack('>I',b[12:16])[0])
def split_frames(b):
    o=struct.unpack('>H',b[2:4])[0]+4
    end=b.rfind(b'\x80\x01\x00\x0c')
    pos=[];i=o
    while True:
        i=b.find(HDR,i,end if end>0 else len(b))
        if i<0:break
        pos.append(i);i+=4
    pos.append(end if end>0 else len(b))
    return [b[pos[k]:pos[k+1]] for k in range(len(pos)-1)]
def pad_to_mp2(frames,fs=1044):
    return b''.join(f+b'\0'*(fs-len(f)) for f in frames)
def decode_ffmpeg(b):
    fr=split_frames(b); raw=pad_to_mp2(fr)
    p=subprocess.run(['ffmpeg','-v','error','-f','mp3','-i','-','-f','s16le','-ac','1','-'],input=raw,capture_output=True)
    return fr,p.stdout,p.stderr
if __name__=='__main__':
    import json
    rows=json.load(open('EVENT_ADX_E.AFS.json'))
    f=open('/home/rafaelfrequiao/projects/sa2-zeebo-stuff/disc/files/SONIC2/EVENT_ADX_E.AFS','rb')
    r=rows[5];f.seek(r['off']);b=f.read(r['size'])
    fr,pcm,err=decode_ffmpeg(b)
    print(len(fr),[len(x) for x in fr[:8]],len(pcm)//2,r['total'],err[:300])
    import array;a=array.array('h');a.frombytes(pcm);print(max(a),min(a),sum(abs(x) for x in a)/len(a))
