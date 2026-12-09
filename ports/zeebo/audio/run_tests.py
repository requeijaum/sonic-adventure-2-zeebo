#!/usr/bin/env python3
"""Host test: C integer decoder (adx_test) vs the independent Python reference (adx_ref.py),
on real files from the disc.  Compares raw s16 output byte for byte."""
import glob, os, struct, subprocess, sys, hashlib
HERE = os.path.dirname(os.path.abspath(__file__))
D = os.environ.get('D', os.path.expanduser('~/projects/sa2-zeebo-stuff/disc/files/SONIC2'))
sys.path.insert(0, HERE)
import adx_ref

def run(cmd):
    return subprocess.run(cmd, capture_output=True, text=True)

def header(f):
    h = open(f, 'rb').read(0x30)
    ver = h[18]
    loop = ver == 3 and struct.unpack('>I', h[0x18:0x1c])[0] != 0
    return h[7], struct.unpack('>I', h[8:12])[0], struct.unpack('>I', h[12:16])[0], loop

def check(name, loops, chunk, mode=1):
    f = os.path.join(D, name)
    ch, rate, total, loop = header(f)
    ch2, rate2, total2, hl, ls, le, out = adx_ref.decode(f, loops, mode)
    ref = bytearray()
    n = len(out[0])
    for i in range(n):
        for c in range(ch2):
            ref += struct.pack('<h', out[c][i])
    r = run(['env', 'ADX_MODE=%d' % mode, os.path.join(HERE, 'adx_test'), f, '/tmp/adx_c.raw', str(loops), str(chunk)])
    got = open('/tmp/adx_c.raw', 'rb').read()
    ok = (got == bytes(ref))
    print(('PASS' if ok else 'FAIL'), name, f'mode={mode} ch={ch} rate={rate} total={total} loop={hl} ls={ls} le={le} loops={loops} chunk={chunk}',
          f'frames={n} sha1={hashlib.sha1(got).hexdigest()[:10]}')
    return ok

if __name__ == '__main__':
    ok = True
    r = run([os.path.join(HERE, 'adx_test'), '--coef'])
    print(r.stdout.strip()); ok &= (r.returncode == 0)
    # (file, loops, read chunk in frames) - chunk sizes chosen to straddle block/loop boundaries
    cases = [('ADVSNG_1.ADX', 0, 1000), ('ADVSNG_1.ADX', 2, 777), ('CHAO_NEW_GARDEN.ADX', 0, 4096),
             ('CHAO_NEW_GARDEN.ADX', 3, 331), ('CONTINUE.ADX', 2, 1024), ('CHAO_G_DEAD.ADX', 2, 1),
             ('CHAO_R_ITEM_GET.ADX', 1, 513), ('CHAO_G_BORN_C.ADX', 0, 2048),
             ('CHAO_G_RADICASE4.ADX', 2, 1500), ('CHAO_K_SING_DARK1.ADX', 0, 700)]  # mono 22.05 kHz, looped and not
    extra = os.environ.get('EXTRA', '')
    for e in [x for x in extra.split(',') if x]:
        cases.append((e, 2, 999))
    cases = [c + (m,) for m in (1, 0) for c in cases]
    for c in cases:
        try:
            ok &= check(*c)
        except Exception as e:
            print('ERROR', c, e); ok = False
    print('ALL PASS' if ok else 'SOME FAILED')
    sys.exit(0 if ok else 1)
