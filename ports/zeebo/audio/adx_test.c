/* adx_test: adx_test file.adx out.raw loops [chunk]   (loops: -1 forever(capped by max_frames), 0 none, n)
 * also: adx_test --coef  (checks the table vs the double computation) */
#define ADX_WITH_DOUBLE 1
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include "adx_dec.h"
static int rd(void *u, uint32_t off, uint8_t *b, int n){ FILE*f=u; if(fseek(f,off,SEEK_SET))return -1; return (int)fread(b,1,n,f);}
int main(int argc,char**argv){
  if(argc>1 && !strcmp(argv[1],"--coef")){
    int rates[]={22050,32000,44100},bad=0;
    for(int k=0;k<3;k++){int a,b,c,d; adx_coef_double(500,rates[k],&a,&b); adx_coef_table(500,rates[k],&c,&d);
      printf("rate %d double:%d,%d table:%d,%d\n",rates[k],a,b,c,d); bad|=(a!=c||b!=d);}
    return bad;
  }
  if(argc<4)return 2;
  FILE*f=fopen(argv[1],"rb"); FILE*o=fopen(argv[2],"wb"); int loops=atoi(argv[3]); int chunk=argc>4?atoi(argv[4]):1000;
  adx_stream s; int r=adx_stream_open(&s,rd,f,loops,getenv("ADX_MODE")?atoi(getenv("ADX_MODE")):1); if(r){fprintf(stderr,"open %d\n",r);return 1;}
  fprintf(stderr,"ch=%d rate=%d total=%u loop=%d ls=%u le=%u c1=%d c2=%d\n",s.info.ch,s.info.rate,s.info.total,s.info.loop,s.info.loop_start,s.info.loop_end,s.info.c1,s.info.c2);
  int16_t *buf=malloc(chunk*2*2); long tot=0; long cap=(loops<0)?(long)s.info.total*3:1L<<40;
  clock_t t0=clock();
  for(;;){ int n=adx_stream_read(&s,buf,chunk); if(n<=0)break; fwrite(buf,2,(size_t)n*s.info.ch,o); tot+=n; if(tot>=cap)break; }
  double dt=(double)(clock()-t0)/CLOCKS_PER_SEC;
  fprintf(stderr,"frames=%ld  decode time %.4fs  (%.1f Mframes/s)\n",tot,dt,tot/dt/1e6);
  fclose(o); return 0; }
