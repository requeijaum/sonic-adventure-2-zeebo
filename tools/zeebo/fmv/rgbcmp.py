import sys, numpy as np, math
a,b,W,H=sys.argv[1],sys.argv[2],int(sys.argv[3]),int(sys.argv[4]); fs=W*H*2
A=np.fromfile(a,np.uint16); B=np.fromfile(b,np.uint16); n=min(len(A),len(B))//(W*H); A=A[:n*W*H];B=B[:n*W*H]
def ex(x): return np.stack([((x>>11)&31)<<3,((x>>5)&63)<<2,(x&31)<<3],-1).astype(np.int32)
mse=0;worst=1e9
for i in range(n):
    d=ex(A[i*W*H:(i+1)*W*H])-ex(B[i*W*H:(i+1)*W*H]); m=(d*d).mean(); mse+=m; worst=min(worst,10*math.log10(255**2/max(m,1e-9)))
print(f"frames={n} RGB565 PSNR avg={10*math.log10(255**2/(mse/n)):.2f} worst={worst:.2f} identical_px={(A==B).mean()*100:.1f}%")
