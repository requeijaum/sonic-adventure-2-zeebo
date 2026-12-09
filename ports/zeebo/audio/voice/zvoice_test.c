/* host test: stub platform (malloc buffers, fake clock). Plays clips through zvoice and compares the buffer with ahx_read. */
#include "zvoice.h"
#include "ahx_dec.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned now_ms; static short *buf[2]; static int fr[2], playing[2], paused[2], t0[2], vol[2]; static unsigned tp[2];
short *zpcm_open(int s,int f){ free(buf[s]); buf[s]=malloc((size_t)f*2); fr[s]=f; return buf[s]; }
int zpcm_play(int s,int f,int v){ (void)f; playing[s]=1; t0[s]=now_ms; vol[s]=v; return 0; }
int zpcm_playing(int s){ return playing[s] && (paused[s] || now_ms-t0[s] < (unsigned)(fr[s]*1000LL/22050+50)); }
void zpcm_stop(int s){ playing[s]=0; }
void zpcm_pause(int s,int on){ if(on&&!paused[s]) tp[s]=now_ms-t0[s]; if(!on&&paused[s]) t0[s]=now_ms-tp[s]; paused[s]=on; }
void zpcm_volume(int s,int v){ vol[s]=v; }
unsigned zpcm_time_ms(int s){ return paused[s]?tp[s]:now_ms-t0[s]; }
void *zeebo_file_open(const char*p,int*sz){ FILE*f=fopen(p,"rb"); if(!f)return 0; fseek(f,0,SEEK_END); *sz=(int)ftell(f); return f; }
int zeebo_file_read(void*f,int off,void*b,int n){ if(fseek(f,off,SEEK_SET))return -1; return (int)fread(b,1,n,f); }
void zeebo_file_close(void*f){ fclose(f); }
static int frd(void*u,uint32_t off,uint8_t*b,int n){ return zeebo_file_read(u,(int)off,b,n); }
int main(int argc,char**argv){
    int ids[]={5,100,2677,0,1234}; int i,bad=0; void*f; int sz; afs_entry tab[4096];
    (void)argc; zvoice_set_archive(argv[1]); f=zeebo_file_open(argv[1],&sz); afs_read_toc(frd,f,tab,4096);
    for(i=0;i<5;i++){
        ahx_stream s; int16_t *ref; int n,st,polls=0,saw_prep=0;
        ahx_open(&s,frd,f,tab[ids[i]].off,tab[ids[i]].size); ref=malloc((size_t)s.total*2); n=ahx_read(&s,ref,(int)s.total);
        zvoice_start(0,ids[i],80); if(zvoice_stat(0)==ZV_PREP) saw_prep=1;
        while((st=zvoice_poll(0))==ZV_PREP) polls++;
        if(st!=ZV_PLAYING||!playing[0]||vol[0]!=80||memcmp(buf[0],ref,(size_t)n*2)||fr[0]!=n) { printf("clip %d FAIL st=%d\n",ids[i],st); bad++; }
        now_ms+=300; { unsigned t=zvoice_time_ms(0); zvoice_pause(0,1); now_ms+=1000; if(zvoice_time_ms(0)!=t) {printf("pause time FAIL\n");bad++;} zvoice_pause(0,0); now_ms+=100; if(zvoice_time_ms(0)<t+95||zvoice_time_ms(0)>t+105){printf("resume time FAIL %u %u\n",t,zvoice_time_ms(0));bad++;} }
        now_ms+=(unsigned)(n*1000LL/22050)+100; if(zvoice_poll(0)!=ZV_PLAYEND){printf("end FAIL\n");bad++;}
        printf("clip %d: %d samples (%.2fs) prep polls %d (chunk %d) prep_seen=%d final=%d\n",ids[i],n,n/22050.0,polls+1,ZVOICE_CHUNK,saw_prep,zvoice_stat(0));
        free(ref);
    }
    zvoice_start(1,99999,100); if(zvoice_stat(1)!=ZV_PLAYEND){printf("bad id FAIL\n");bad++;}
    zvoice_start(1,7,100); zvoice_stop(1); if(zvoice_stat(1)!=ZV_STOP||playing[1]){printf("stop FAIL\n");bad++;}
    zvoice_shutdown(); printf(bad?"FAILED\n":"ALL PASS\n"); return bad;
}
