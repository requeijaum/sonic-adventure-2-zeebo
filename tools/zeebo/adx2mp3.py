import sys,os,struct,json,subprocess,hashlib,glob
BR=sys.argv[1]; src=sys.argv[2]; dst=sys.argv[3]
os.makedirs(dst,exist_ok=True)
def run(a): return subprocess.run(a,capture_output=True,text=True)
for f in sorted(glob.glob(src+'/*.ADX')):
    n=os.path.basename(f)[:-4].lower()
    h=open(f,'rb').read(0x40)
    ch=h[7]; rate=struct.unpack('>I',h[8:12])[0]; tot=struct.unpack('>I',h[12:16])[0]
    lf,ls,_,le,_=struct.unpack('>IIIII',h[0x18:0x2c])
    loop=(lf!=0 and le>ls)
    base=['ffmpeg','-v','error','-y','-i',f]
    enc=['-c:a','libmp3lame','-b:a',BR,'-ac','2']
    r=run(base+['-af','aresample=44100']+enc+['-ar','44100',f'{dst}/{n}.mp3']); 
    if r.returncode: print('FAIL',n,r.stderr); continue
    j=dict(source=os.path.basename(f),adx_rate=rate,adx_channels=ch,adx_total_samples=tot,adx_duration_s=tot/rate,mp3=n+'.mp3',mp3_rate=44100,mp3_ch=2,bitrate=BR,frame_samples=1152,encoder_delay_samples=1105,loop=None)
    if loop:
        s44=round(ls*44100/rate); e44=round(le*44100/rate)
        j['loop']=dict(adx_samples=dict(start=ls,end=le),mp3_samples_44k=dict(start=s44,end=e44),mp3_frames_approx=dict(start=s44/1152,end=e44/1152))
        r=run(base+['-af',f'aresample=44100,atrim=start_sample={s44}:end_sample={e44},asetpts=N/SR/TB']+enc+['-ar','44100',f'{dst}/{n}_lp.mp3'])
        if r.returncode: print('FAIL lp',n,r.stderr)
        j['loop_only_mp3']=n+'_lp.mp3'
    for k,fn in (('mp3',n+'.mp3'),('lp',n+'_lp.mp3')):
        p=f'{dst}/{fn}'
        if os.path.exists(p):
            j[k+'_size']=os.path.getsize(p); j[k+'_sha1']=hashlib.sha1(open(p,'rb').read()).hexdigest()
            d=run(['ffmpeg','-v','error','-i',p,'-f','null','-']); j[k+'_decode_ok']=(d.returncode==0 and not d.stderr.strip())
            j[k+'_duration_s']=float(run(['ffprobe','-v','error','-show_entries','format=duration','-of','csv=p=0',p]).stdout)
    json.dump(j,open(f'{dst}/{n}.loop.json','w'),indent=1)
    print(n,'ok',loop)
