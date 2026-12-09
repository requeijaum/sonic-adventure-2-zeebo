#!/usr/bin/env python3
"""Independent ADX reference decoder (pure Python, float coefficients, written from the
format spec - NOT derived from adx_dec.c).  usage: adx_ref.py file.adx out.raw loops [maxframes]
loops: 0 = linear decode ignoring the loop; n>0 = loop region played n extra times.
Output: interleaved s16 little-endian."""
import struct, sys, math

def decode(path, loops, mode=1):
    """mode 1: history kept with 16 fraction bits, unclamped (game-compatible); mode 0: 16-bit history."""
    d = open(path, 'rb').read()
    assert d[0] == 0x80
    off = struct.unpack('>H', d[2:4])[0] + 4
    enc, bsz, bps, ch = d[4], d[5], d[6], d[7]
    rate, total = struct.unpack('>II', d[8:16])
    cutoff = struct.unpack('>H', d[16:18])[0]
    ver = d[18]
    assert (enc, bsz, bps) == (3, 18, 4)
    a = math.sqrt(2) - math.cos(2 * math.pi * cutoff / rate)
    b = math.sqrt(2) - 1
    c = (a - math.sqrt((a + b) * (a - b))) / b
    k1 = int(round(c * 2 * 4096)); k2 = int(round(-c * c * 4096))
    # linear decode of the whole file, per channel
    chans = [[] for _ in range(ch)]
    hist = [[0, 0] for _ in range(ch)]
    pos = off
    ngroups = (total + 31) // 32
    for g in range(ngroups):
        for ci in range(ch):
            fr = d[pos:pos + 18]; pos += 18
            sc = (fr[0] << 8) | fr[1]
            if sc & 0x8000:
                raise SystemExit('EOF frame before total')
            sc = (sc & 0x1fff) + 1
            s1, s2 = hist[ci]
            for byte in fr[2:]:
                for nib in (byte >> 4, byte & 15):
                    if nib >= 8: nib -= 16
                    if mode == 1:
                        x = ((k1 * s1 + k2 * s2) >> 12) + ((nib * sc) << 16)   # Q16 history
                        chans[ci].append(max(-32768, min(32767, x >> 16)))
                        s2 = s1; s1 = x
                    else:
                        v = (k1 * s1 + k2 * s2) >> 12
                        v += nib * sc
                        v = max(-32768, min(32767, v))
                        chans[ci].append(v); s2 = s1; s1 = v
            hist[ci] = [s1, s2]
    chans = [x[:total] for x in chans]
    ls = le = 0
    has_loop = False
    if ver == 3 and struct.unpack('>I', d[0x18:0x1c])[0]:
        ls = struct.unpack('>I', d[0x1c:0x20])[0]; le = struct.unpack('>I', d[0x24:0x28])[0]
        has_loop = (le > ls and le <= total)
    if has_loop and loops != 0:
        # first pass to loop end, then `loops` repeats of [ls, le), then the tail after le
        out = [x[:le] + x[ls:le] * loops + x[le:] for x in chans]
        # with finite loops the stream continues after the last repeat: tail = [le, total)
    else:
        out = chans
    return ch, rate, total, has_loop, ls, le, out

if __name__ == '__main__':
    ch, rate, total, hl, ls, le, out = decode(sys.argv[1], int(sys.argv[3]), int(__import__('os').environ.get('ADX_MODE', '1')))
    n = len(out[0])
    if len(sys.argv) > 4: n = min(n, int(sys.argv[4]))
    buf = bytearray()
    for i in range(n):
        for c in range(ch): buf += struct.pack('<h', out[c][i])
    open(sys.argv[2], 'wb').write(buf)
    print(f'ch={ch} rate={rate} total={total} loop={hl} ls={ls} le={le} frames_out={n}')
