#!/usr/bin/env python3
"""psnr.py A.yuv B.yuv W H : per-plane PSNR and max abs diff of two yuv420p raw files (numpy-free)."""
import sys, math
a, b, W, H = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
fs = W * H * 3 // 2
try:
    import numpy as np
except ImportError:
    np = None
fa, fb = open(a, 'rb'), open(b, 'rb')
n = 0; worst = 1e9; mse_y = mse_c = 0.0; maxd = 0; exact = 0
ys = W * H
while True:
    x = fa.read(fs); y = fb.read(fs)
    if len(x) < fs or len(y) < fs: break
    xa = np.frombuffer(x, np.uint8).astype(np.int32); ya = np.frombuffer(y, np.uint8).astype(np.int32)
    d = xa - ya
    m = (d[:ys] ** 2).mean(); mc = (d[ys:] ** 2).mean()
    mse_y += m; mse_c += mc; maxd = max(maxd, int(abs(d).max()))
    p = 99.0 if m == 0 else 10 * math.log10(255 * 255 / m)
    worst = min(worst, p); n += 1; exact += (m == 0 and mc == 0)
f = lambda m: 99.0 if m == 0 else 10 * math.log10(255 * 255 / m)
print(f"frames={n} exact_frames={exact} Y_PSNR_avg={f(mse_y/n):.2f} C_PSNR_avg={f(mse_c/n):.2f} worstY={worst:.2f} maxabs={maxd}")
