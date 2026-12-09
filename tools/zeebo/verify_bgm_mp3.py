import numpy as np,sys
for n in ['TITLE','ITEM_GET','C_ESCAP1']:
    r=np.fromfile(f'../tmp/{n}.ref.raw','<i2').reshape(-1,2).astype(float)
    m=np.fromfile(f'../tmp/{n}.mp3.raw','<i2').reshape(-1,2).astype(float)
    # alignment via FFT xcorr of mono, first 10 s
    N=min(len(r),len(m),320000)
    a=r[:N].mean(1);b=m[:N+3000].mean(1)
    L=1<<int(np.ceil(np.log2(N+len(b))))
    c=np.fft.irfft(np.fft.rfft(b,L)*np.conj(np.fft.rfft(a,L)),L)
    lag=int(np.argmax(c[:4000]))  # mp3 delayed by lag
    n2=min(len(r),len(m)-lag)
    R=r[:n2];M=m[lag:lag+n2]
    corr=np.corrcoef(R.ravel(),M.ravel())[0,1]
    rms=lambda x:np.sqrt((x**2).mean())
    # spectral: log-spectrum band energy corr
    def spec(x):
        x=x.mean(1)[:len(x)//4096*4096].reshape(-1,4096)*np.hanning(4096);return np.abs(np.fft.rfft(x,axis=1)).mean(0)
    sr,sm=spec(R),spec(M);f=np.arange(len(sr))*32000/4096
    band=lambda s,lo,hi:s[(f>=lo)&(f<hi)].sum()
    print(n,'ref',len(r)/32000,'s mp3',len(m)/32000,'s diff_ms',(len(m)-len(r))/32,'lag',lag,'corr %.4f'%corr,'rms ratio %.4f'%(rms(M)/rms(R)),
      'SNR dB %.1f'%(20*np.log10(rms(R)/rms(R-M))),'bands 0-4k/4-8k/8-16k ratio',[round(band(sm,lo,hi)/band(sr,lo,hi),3) for lo,hi in((0,4000),(4000,8000),(8000,16000))])
